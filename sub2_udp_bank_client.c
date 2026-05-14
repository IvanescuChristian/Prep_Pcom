// === SUBIECTUL 2 (Lab 6 - UDP Banking Stop-and-Wait) - CLIENT ===
//
// LOGICA:
// Clientul trimite comenzi pe UDP cu numar de secventa.
// Dupa fiecare sendto(), asteapta ACK cu recvfrom().
// Daca recvfrom() da timeout (EWOULDBLOCK/EAGAIN), retrimite pachetul.
// Daca primeste ACK cu seq-ul corect, proceseaza raspunsul.
//
// TIMEOUT:
// Setam SO_RCVTIMEO pe socket cu setsockopt(). Daca recvfrom() nu
// primeste nimic in intervalul dat, returneaza -1 cu errno = EWOULDBLOCK.
// Asta ne semnaleaza sa retrimitem.
//
// MULTIPLEXARE:
// Clientul nu foloseste poll aici pentru simplitate.
// Citeste de la STDIN, trimite, asteapta raspuns (cu retry la timeout).
// Intr-o varianta mai complexa s-ar putea folosi poll pe STDIN + socket.

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#define MAX_PAYLOAD 1024

struct udp_packet {
    int seq;
    char payload[MAX_PAYLOAD];
};

// Functia care trimite un pachet si asteapta ACK cu retry la timeout.
//
// Logica:
// 1. Punem comanda in pkt.payload si setam pkt.seq
// 2. Trimitem cu sendto()
// 3. Intram in loop de asteptare:
//    - recvfrom() se deblocheaza fie cand vine un raspuns, fie la timeout
//    - Daca timeout (errno == EWOULDBLOCK || EAGAIN):
//        -> Retrimitem pachetul (sendto din nou)
//    - Daca am primit date:
//        -> Verificam ca resp.seq == pkt.seq (e ACK-ul nostru)
//        -> Daca da, iesim din loop si afisam raspunsul
//        -> Daca nu, retrimitem (am primit ceva vechi)
//    - La eroare generala, iesim
int send_and_wait(int sockfd, struct sockaddr_in *serv_addr,
                  struct udp_packet *pkt, struct udp_packet *resp) {
    socklen_t slen = sizeof(*serv_addr);
    int rc;

    rc = sendto(sockfd, pkt, sizeof(struct udp_packet), 0,
                (struct sockaddr *)serv_addr, slen);
    if (rc < 0) { perror("sendto"); return -1; }

    while (1) {
        rc = recvfrom(sockfd, resp, sizeof(struct udp_packet), 0, NULL, NULL);

        if (rc < 0) {
            if (errno == EWOULDBLOCK || errno == EAGAIN) {
                // Timeout - retrimitem pachetul
                sendto(sockfd, pkt, sizeof(struct udp_packet), 0,
                       (struct sockaddr *)serv_addr, slen);
            } else {
                perror("recvfrom");
                return -1;
            }
        } else {
            // Am primit raspuns - verificam seq-ul
            if (resp->seq == pkt->seq) {
                return 0;
            }
            // Seq gresit - retrimitem
            sendto(sockfd, pkt, sizeof(struct udp_packet), 0,
                   (struct sockaddr *)serv_addr, slen);
        }
    }
}

int main(int argc, char *argv[]) {
    if (argc != 3) {
        printf("Usage: %s IP PORT\n", argv[0]);
        return 1;
    }

    uint16_t port = atoi(argv[2]);

    // Socket UDP
    int sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sockfd < 0) { perror("socket"); exit(1); }

    // Setam timeout de 250ms pe recvfrom
    // Fara timeout, recvfrom s-ar bloca la infinit daca ACK-ul se pierde
    struct timeval timeout;
    timeout.tv_sec = 0;
    timeout.tv_usec = 250000;
    setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));

    struct sockaddr_in serv_addr;
    memset(&serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(port);
    inet_pton(AF_INET, argv[1], &serv_addr.sin_addr.s_addr);

    int seq = 0;
    struct udp_packet pkt, resp;

    // La conectare, trimitem HELLO pentru a primi ID-ul
    pkt.seq = seq++;
    strcpy(pkt.payload, "HELLO");
    if (send_and_wait(sockfd, &serv_addr, &pkt, &resp) == 0) {
        printf("%s\n", resp.payload);
    }

    // Loop principal: citim comenzi de la tastatura
    char buf[MAX_PAYLOAD];
    while (fgets(buf, sizeof(buf), stdin)) {
        buf[strcspn(buf, "\n")] = 0;

        if (strlen(buf) == 0) continue;

        pkt.seq = seq++;
        strcpy(pkt.payload, buf);

        if (send_and_wait(sockfd, &serv_addr, &pkt, &resp) == 0) {
            // Verificam daca serverul ne-a cerut sa ne oprim
            if (strcmp(resp.payload, "SERVER_EXIT") == 0) {
                printf("SE INCHIDE\n");
                break;
            }
            if (strcmp(resp.payload, "DISCONNECT_OK") == 0) {
                printf("SE INCHIDE\n");
                break;
            }
            printf("%s\n", resp.payload);
        }
    }

    close(sockfd);
    return 0;
}
