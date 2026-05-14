// === SUBIECTUL 3 (Lab 7 - TCP Banking) - SERVER ===
//
// LOGICA GENERALA:
// Serverul TCP tine un array de conturi bancare. Fiecare client e identificat
// prin file descriptor-ul returnat de accept(). Comunicarea se face cu pachete
// de dimensiune fixa (struct chat_packet) trimise cu send_all/recv_all.
//
// MULTIPLEXARE CU POLL:
// poll() ne permite sa ascultam pe mai multi descriptori simultan:
// - fds[0] = STDIN (pentru comanda EXIT a serverului)
// - fds[1] = listenfd (pentru clienti noi care fac connect)
// - fds[2..n] = socketurile clientilor conectati (pentru comenzi)
//
// Cand poll() se deblocheaza, verificam revents & POLLIN pe fiecare fd
// pentru a sti de unde au venit date.
//
// PROCESAREA COMENZILOR:
// - TRANSFER: parsam cu sscanf, cautam conturi in array, verificam conditii
// - LIST: iteram array-ul si construim un string tabelar
// - EXIT: marcam contul OFFLINE, inchidem fd-ul, scoatem din poll_fds
//
// TRIMITERE SERVER_EXIT:
// Cand serverul primeste EXIT de la STDIN, trimite un pachet special
// "SERVER_EXIT" la toti clientii conectati, apoi se opreste.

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

#include "common.h"

#define MAX_CLIENTS 100

#define DIE(assertion, call_description) \
  do { if (assertion) { perror(call_description); exit(EXIT_FAILURE); } } while(0)

struct account {
    int fd;
    int balance;
    int is_online;
};

struct account accounts[MAX_CLIENTS];
int acc_count = 0;

int main(int argc, char *argv[]) {
    if (argc != 2) {
        printf("Usage: %s PORT\n", argv[0]);
        return 1;
    }

    uint16_t port = atoi(argv[1]);

    // Cream socket TCP (SOCK_STREAM)
    int listenfd = socket(AF_INET, SOCK_STREAM, 0);
    DIE(listenfd < 0, "socket");

    // Permitem reutilizarea portului (util la restart rapid)
    int enable = 1;
    setsockopt(listenfd, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(int));

    // Bind pe INADDR_ANY = ascultam pe toate interfetele
    struct sockaddr_in serv_addr;
    memset(&serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(port);
    serv_addr.sin_addr.s_addr = INADDR_ANY;

    int rc = bind(listenfd, (struct sockaddr *)&serv_addr, sizeof(serv_addr));
    DIE(rc < 0, "bind");

    // listen() pune socketul in mod pasiv - asteapta conexiuni
    // MAX_CLIENTS = cate conexiuni pot fi in coada de asteptare
    rc = listen(listenfd, MAX_CLIENTS);
    DIE(rc < 0, "listen");

    // Configuram poll: STDIN pe pozitia 0, listenfd pe pozitia 1
    struct pollfd poll_fds[MAX_CLIENTS + 2];
    poll_fds[0].fd = STDIN_FILENO;
    poll_fds[0].events = POLLIN;
    poll_fds[1].fd = listenfd;
    poll_fds[1].events = POLLIN;
    int num_sockets = 2;

    while (1) {
        // poll() se blocheaza pana cand apare un eveniment pe oricare fd
        // -1 = asteapta la infinit (fara timeout)
        rc = poll(poll_fds, num_sockets, -1);
        DIE(rc < 0, "poll");

        // ====== VERIFICAM STDIN (pozitia 0) ======
        // Singura comanda acceptata de server e EXIT
        if (poll_fds[0].revents & POLLIN) {
            char buf[256];
            if (fgets(buf, sizeof(buf), stdin)) {
                if (strncmp(buf, "EXIT", 4) == 0) {
                    // Trimitem SERVER_EXIT la toti clientii conectati
                    // Incepem de la pozitia 2 (0=stdin, 1=listen)
                    struct chat_packet p;
                    strcpy(p.message, "SERVER_EXIT");
                    p.len = strlen(p.message) + 1;
                    for (int i = 2; i < num_sockets; i++) {
                        send_all(poll_fds[i].fd, &p, sizeof(p));
                    }
                    break;
                }
            }
        }

        // ====== VERIFICAM LISTEN SOCKET (pozitia 1) ======
        // Daca vine un eveniment aici, inseamna ca un client face connect()
        if (poll_fds[1].revents & POLLIN) {
            struct sockaddr_in cli_addr;
            socklen_t cli_len = sizeof(cli_addr);

            // accept() scoate conexiunea din coada si returneaza un fd nou
            // Acest fd e canalul direct de comunicare cu clientul respectiv
            int newsockfd = accept(listenfd,
                                   (struct sockaddr *)&cli_addr, &cli_len);
            DIE(newsockfd < 0, "accept");

            // Adaugam noul fd in array-ul de poll
            poll_fds[num_sockets].fd = newsockfd;
            poll_fds[num_sockets].events = POLLIN;
            num_sockets++;

            // Cream contul: fd-ul devine ID-ul clientului
            accounts[acc_count].fd = newsockfd;
            accounts[acc_count].balance = 100;
            accounts[acc_count].is_online = 1;
            acc_count++;

            // Trimitem mesajul de bun venit cu ID-ul
            struct chat_packet welcome;
            sprintf(welcome.message, "Bun venit. Ai ID-ul %d.", newsockfd);
            welcome.len = strlen(welcome.message) + 1;
            send_all(newsockfd, &welcome, sizeof(welcome));
        }

        // ====== VERIFICAM SOCKETURILE CLIENTILOR (pozitiile 2..n) ======
        for (int i = 2; i < num_sockets; i++) {
            if (poll_fds[i].revents & POLLIN) {
                struct chat_packet p;
                // recv_all primeste exact sizeof(p) octeti
                // Returneaza 0 daca clientul a inchis conexiunea
                rc = recv_all(poll_fds[i].fd, &p, sizeof(p));

                if (rc <= 0) {
                    // Clientul s-a deconectat brusc (Ctrl+C sau crash)
                    // Marcam contul OFFLINE
                    for (int a = 0; a < acc_count; a++) {
                        if (accounts[a].fd == poll_fds[i].fd) {
                            accounts[a].is_online = 0;
                            break;
                        }
                    }
                    close(poll_fds[i].fd);

                    // Scoatem fd-ul din array-ul de poll
                    // Mutam toate elementele cu o pozitie la stanga
                    for (int j = i; j < num_sockets - 1; j++) {
                        poll_fds[j] = poll_fds[j + 1];
                    }
                    num_sockets--;
                    i--;
                } else {
                    int sender_fd = poll_fds[i].fd;
                    struct chat_packet response;
                    memset(&response, 0, sizeof(response));

                    // ---- Comanda LIST ----
                    // Iteram toate conturile si construim un tabel text
                    if (strncmp(p.message, "LIST", 4) == 0) {
                        strcpy(response.message, "CONT BALANTA STARE\n");
                        for (int a = 0; a < acc_count; a++) {
                            char line[64];
                            sprintf(line, "%d %d %s\n",
                                    accounts[a].fd,
                                    accounts[a].balance,
                                    accounts[a].is_online ? "ONLINE" : "OFFLINE");
                            strcat(response.message, line);
                        }
                        response.len = strlen(response.message) + 1;
                        send_all(sender_fd, &response, sizeof(response));
                    }
                    // ---- Comanda TRANSFER ----
                    // Parsam target si amount cu sscanf
                    // Cautam ambele conturi, verificam conditii
                    else if (strncmp(p.message, "TRANSFER", 8) == 0) {
                        int target_fd, amount;
                        if (sscanf(p.message, "TRANSFER %d %d",
                                   &target_fd, &amount) == 2) {
                            int sender_idx = -1;
                            int target_idx = -1;
                            for (int a = 0; a < acc_count; a++) {
                                if (accounts[a].fd == sender_fd) sender_idx = a;
                                if (accounts[a].fd == target_fd) target_idx = a;
                            }

                            if (target_idx == -1) {
                                sprintf(response.message,
                                    "Contul catre care doresti sa transferi (%d) nu exista.",
                                    target_fd);
                            } else if (accounts[sender_idx].balance < amount) {
                                sprintf(response.message,
                                    "Balanta ta (%d) este mai mica decat suma ce se doreste a fi transferata.",
                                    accounts[sender_idx].balance);
                            } else {
                                accounts[sender_idx].balance -= amount;
                                accounts[target_idx].balance += amount;
                                sprintf(response.message,
                                    "Ai transferat %d u.m. catre contul %d. Noua ta balanta este %d.",
                                    amount, target_fd,
                                    accounts[sender_idx].balance);
                            }
                            response.len = strlen(response.message) + 1;
                            send_all(sender_fd, &response, sizeof(response));
                        }
                    }
                    // ---- Comanda EXIT ----
                    // Marcam contul OFFLINE si inchidem fd-ul
                    else if (strncmp(p.message, "EXIT", 4) == 0) {
                        for (int a = 0; a < acc_count; a++) {
                            if (accounts[a].fd == sender_fd) {
                                accounts[a].is_online = 0;
                                break;
                            }
                        }
                        close(poll_fds[i].fd);
                        for (int j = i; j < num_sockets - 1; j++) {
                            poll_fds[j] = poll_fds[j + 1];
                        }
                        num_sockets--;
                        i--;
                    }
                }
            }
        }
    }

    // Cleanup: inchidem toate socketurile ramase
    for (int i = 1; i < num_sockets; i++) {
        close(poll_fds[i].fd);
    }
    return 0;
}
