// === SUBIECTUL 3 (Lab 7 - TCP Banking) - CLIENT ===
//
// LOGICA:
// Clientul TCP se conecteaza la server si apoi monitorizeaza 2 surse cu poll:
// - STDIN (tastatura) - pentru a trimite comenzi
// - socketul TCP - pentru a primi raspunsuri sau SERVER_EXIT
//
// La pornire, dupa connect(), primeste automat mesajul de bun venit de la
// server (care contine ID-ul = file descriptor-ul alocat de server).
//
// Cand citim o comanda de la tastatura, o impachetam in struct chat_packet
// si o trimitem cu send_all(). Apoi poll se va debloca din nou cand vine
// raspunsul de la server pe socket.
//
// Daca primim "SERVER_EXIT" inseamna ca serverul se opreste si trebuie
// sa ne inchidem si noi.
//
// Daca trimitem "EXIT", ne oprim dupa trimitere.

#include <arpa/inet.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include "common.h"

#define DIE(assertion, call_description) \
  do { if (assertion) { perror(call_description); exit(EXIT_FAILURE); } } while(0)

int main(int argc, char *argv[]) {
    if (argc != 3) {
        printf("Usage: %s IP PORT\n", argv[0]);
        return 1;
    }

    uint16_t port = atoi(argv[2]);

    // Cream socket TCP
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    DIE(sockfd < 0, "socket");

    // Completam adresa serverului
    struct sockaddr_in serv_addr;
    memset(&serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(port);
    inet_pton(AF_INET, argv[1], &serv_addr.sin_addr.s_addr);

    // connect() initiaza three-way handshake cu serverul
    int rc = connect(sockfd, (struct sockaddr *)&serv_addr, sizeof(serv_addr));
    DIE(rc < 0, "connect");

    // Primim mesajul de bun venit (serverul il trimite imediat dupa accept)
    struct chat_packet welcome;
    rc = recv_all(sockfd, &welcome, sizeof(welcome));
    if (rc > 0) {
        printf("%s\n", welcome.message);
    }

    // Configuram poll pe 2 descriptori: STDIN si socketul TCP
    struct pollfd poll_fds[2];
    poll_fds[0].fd = STDIN_FILENO;
    poll_fds[0].events = POLLIN;
    poll_fds[1].fd = sockfd;
    poll_fds[1].events = POLLIN;

    struct chat_packet sent_packet;
    struct chat_packet recv_packet;

    while (1) {
        rc = poll(poll_fds, 2, -1);
        DIE(rc < 0, "poll");

        // ====== DATE DE LA TASTATURA ======
        if (poll_fds[0].revents & POLLIN) {
            char buf[MSG_MAXSIZE + 1];
            if (fgets(buf, sizeof(buf), stdin) == NULL) {
                break;
            }

            // Eliminam newline-ul de la fgets
            buf[strcspn(buf, "\n")] = 0;

            // Impachetam si trimitem
            sent_packet.len = strlen(buf) + 1;
            strcpy(sent_packet.message, buf);
            send_all(sockfd, &sent_packet, sizeof(sent_packet));

            // Daca am trimis EXIT, ne oprim
            if (strcmp(buf, "EXIT") == 0) {
                printf("SE INCHIDE\n");
                break;
            }
        }

        // ====== DATE DE LA SERVER ======
        if (poll_fds[1].revents & POLLIN) {
            int rc_recv = recv_all(sockfd, &recv_packet, sizeof(recv_packet));
            if (rc_recv <= 0) {
                // Serverul a inchis conexiunea brusc
                printf("SE INCHIDE\n");
                break;
            }

            // Verificam daca e mesaj de oprire de la server
            if (strcmp(recv_packet.message, "SERVER_EXIT") == 0) {
                printf("SE INCHIDE\n");
                break;
            }

            // Afisam raspunsul
            printf("%s\n", recv_packet.message);
        }
    }

    close(sockfd);
    return 0;
}
