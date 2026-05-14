// === SUBIECTUL 2 (Lab 6 - UDP Banking Stop-and-Wait) - SERVER ===
//
// LOGICA GENERALA:
// Spre deosebire de TCP, UDP nu are conexiuni. Nu avem accept/connect.
// Identificam fiecare client prin portul sursa extras din recvfrom().
//
// Protocolul Stop-and-Wait functioneaza asa:
// - Clientul trimite un pachet cu un numar de secventa (seq)
// - Serverul primeste pachetul, proceseaza comanda, trimite ACK cu seq
// - Clientul asteapta ACK-ul. Daca nu vine (timeout), retrimite pachetul.
//
// PROBLEMA DUPLICATELOR:
// Daca serverul primeste pachetul si trimite ACK, dar ACK-ul se pierde,
// clientul retrimite acelasi pachet. Serverul trebuie sa detecteze ca
// e duplicat (seq-ul e <= last_seq_processed) si sa NU proceseze comanda
// din nou (altfel un TRANSFER se aplica de 2 ori!). Doar retrimite ACK-ul.
//
// MULTIPLEXARE:
// Serverul foloseste poll() pe 2 descriptori:
// - socketul UDP (pentru pachete de la clienti)
// - STDIN (pentru comanda EXIT)

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#define MAX_CLIENTS 100
#define MAX_PAYLOAD 1024

// Structura pachetului UDP cu numar de secventa
// seq = numarul de secventa (creste cu 1 la fiecare mesaj nou de la client)
// payload = textul comenzii (ex: "TRANSFER 50633 10") sau raspunsul serverului
struct udp_packet {
    int seq;
    char payload[MAX_PAYLOAD];
};

// Structura contului bancar
// port = portul sursa al clientului (il identifica unic)
// balance = soldul curent
// is_online = 1 daca clientul e conectat, 0 daca a dat EXIT
// last_seq = ultimul seq procesat (pentru detectarea duplicatelor)
struct account {
    int port;
    int balance;
    int is_online;
    int last_seq;
};

struct account accounts[MAX_CLIENTS];
int acc_count = 0;

// Cauta un cont dupa port. Returneaza indexul sau -1.
int find_account(int port) {
    for (int i = 0; i < acc_count; i++) {
        if (accounts[i].port == port)
            return i;
    }
    return -1;
}

// Creaza un cont nou cu balanta 100 si starea ONLINE.
int create_account(int port) {
    accounts[acc_count].port = port;
    accounts[acc_count].balance = 100;
    accounts[acc_count].is_online = 1;
    accounts[acc_count].last_seq = -1;
    return acc_count++;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        printf("Usage: %s PORT\n", argv[0]);
        return 1;
    }

    uint16_t port = atoi(argv[1]);

    // Cream socket UDP (SOCK_DGRAM)
    int sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sockfd < 0) { perror("socket"); exit(1); }

    int enable = 1;
    setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(int));

    // Bind pe INADDR_ANY = ascultam pe toate interfetele
    struct sockaddr_in serv_addr;
    memset(&serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(port);
    serv_addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(sockfd, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
        perror("bind"); exit(1);
    }

    // Configuram poll pe 2 descriptori: STDIN si socketul UDP
    struct pollfd fds[2];
    fds[0].fd = STDIN_FILENO;
    fds[0].events = POLLIN;
    fds[1].fd = sockfd;
    fds[1].events = POLLIN;

    printf("Server pornit pe portul %d\n", port);

    while (1) {
        int rc = poll(fds, 2, -1);
        if (rc < 0) break;

        // Verificam STDIN pentru comanda EXIT
        if (fds[0].revents & POLLIN) {
            char buf[256];
            if (fgets(buf, sizeof(buf), stdin)) {
                if (strncmp(buf, "EXIT", 4) == 0) {
                    // Trimitem mesaj de oprire la toti clientii ONLINE
                    for (int i = 0; i < acc_count; i++) {
                        if (accounts[i].is_online) {
                            struct udp_packet resp;
                            resp.seq = -1;
                            strcpy(resp.payload, "SERVER_EXIT");

                            struct sockaddr_in cli;
                            memset(&cli, 0, sizeof(cli));
                            cli.sin_family = AF_INET;
                            cli.sin_port = htons(accounts[i].port);
                            cli.sin_addr.s_addr = INADDR_ANY;

                            sendto(sockfd, &resp, sizeof(resp), 0,
                                   (struct sockaddr *)&cli, sizeof(cli));
                        }
                    }
                    break;
                }
            }
        }

        // Verificam socketul UDP pentru pachete de la clienti
        if (fds[1].revents & POLLIN) {
            struct udp_packet pkt;
            struct sockaddr_in client_addr;
            socklen_t clen = sizeof(client_addr);

            int bytes = recvfrom(sockfd, &pkt, sizeof(pkt), 0,
                                 (struct sockaddr *)&client_addr, &clen);
            if (bytes < 0) continue;

            // Extragem portul sursa al clientului - acesta e ID-ul lui
            int client_port = ntohs(client_addr.sin_port);

            // Cautam sau cream contul
            int idx = find_account(client_port);
            if (idx == -1) {
                idx = create_account(client_port);
            }

            // Pregatim raspunsul
            struct udp_packet resp;
            resp.seq = pkt.seq;

            // Verificam daca e pachet duplicat
            // Daca seq <= last_seq, inseamna ca am procesat deja aceasta comanda
            // dar ACK-ul s-a pierdut. Retrimitem ACK-ul fara sa procesam din nou.
            if (pkt.seq <= accounts[idx].last_seq) {
                strcpy(resp.payload, "ACK_DUPLICAT");
                sendto(sockfd, &resp, sizeof(resp), 0,
                       (struct sockaddr *)&client_addr, clen);
                continue;
            }

            // Marcam seq-ul ca procesat
            accounts[idx].last_seq = pkt.seq;
            accounts[idx].is_online = 1;

            // Procesam comanda din payload
            if (strncmp(pkt.payload, "HELLO", 5) == 0) {
                // Mesaj initial de la client, trimitem ID-ul
                sprintf(resp.payload, "Bun venit. Ai ID-ul %d.", client_port);
            }
            else if (strncmp(pkt.payload, "LIST", 4) == 0) {
                // Construim lista tuturor conturilor
                strcpy(resp.payload, "CONT BALANTA STARE\n");
                for (int a = 0; a < acc_count; a++) {
                    char line[64];
                    sprintf(line, "%d %d %s\n",
                            accounts[a].port,
                            accounts[a].balance,
                            accounts[a].is_online ? "ONLINE" : "OFFLINE");
                    strcat(resp.payload, line);
                }
            }
            else if (strncmp(pkt.payload, "TRANSFER", 8) == 0) {
                int target_port, amount;
                sscanf(pkt.payload, "TRANSFER %d %d", &target_port, &amount);

                int target_idx = find_account(target_port);

                if (target_idx == -1) {
                    sprintf(resp.payload,
                        "Contul catre care doresti sa transferi (%d) nu exista.",
                        target_port);
                } else if (accounts[idx].balance < amount) {
                    sprintf(resp.payload,
                        "Balanta ta (%d) este mai mica decat suma ce se doreste a fi transferata.",
                        accounts[idx].balance);
                } else {
                    accounts[idx].balance -= amount;
                    accounts[target_idx].balance += amount;
                    sprintf(resp.payload,
                        "Ai transferat %d u.m. catre contul %d. Noua ta balanta este %d.",
                        amount, target_port, accounts[idx].balance);
                }
            }
            else if (strncmp(pkt.payload, "EXIT", 4) == 0) {
                accounts[idx].is_online = 0;
                strcpy(resp.payload, "DISCONNECT_OK");
            }

            // Trimitem raspunsul (care serveste si ca ACK - are acelasi seq)
            sendto(sockfd, &resp, sizeof(resp), 0,
                   (struct sockaddr *)&client_addr, clen);
        }
    }

    close(sockfd);
    return 0;
}
