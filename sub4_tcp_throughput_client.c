// === SUBIECTUL 4 (Lab 8 - TCP Throughput Meter) - CLIENT ===
//
// LOGICA:
// Clientul e foarte simplu. Se conecteaza la server si trimite date
// continuu timp de DURATA_SECUNDE secunde. Datele sunt un buffer de
// 4096 bytes umplut cu caractere oarecare.
//
// Folosim time() pentru a masura cat timp a trecut. time() returneaza
// numarul de secunde de la epoch (1 Jan 1970). Salvam momentul de start
// si cat timp diferenta e mai mica decat durata, continuam sa trimitem.
//
// send() pe TCP poate trimite mai putini octeti decat am cerut, dar
// pentru un test de throughput nu conteaza - oricum datele sunt random.

#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define DIE(assertion, call_description) \
  do { if (assertion) { perror(call_description); exit(EXIT_FAILURE); } } while(0)

int main(int argc, char *argv[]) {
    if (argc != 4) {
        printf("Usage: %s IP PORT DURATA_SECUNDE\n", argv[0]);
        return 1;
    }

    uint16_t port = atoi(argv[2]);
    int durata = atoi(argv[3]);

    // Socket TCP
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    DIE(sockfd < 0, "socket");

    struct sockaddr_in serv_addr;
    memset(&serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(port);
    inet_pton(AF_INET, argv[1], &serv_addr.sin_addr.s_addr);

    // Conectare la server
    int rc = connect(sockfd, (struct sockaddr *)&serv_addr, sizeof(serv_addr));
    DIE(rc < 0, "connect");

    printf("Conectat. Trimit date timp de %d secunde...\n", durata);

    // Buffer de 4096 bytes umplut cu 'A'
    char buffer[4096];
    memset(buffer, 'A', sizeof(buffer));

    // Trimitem continuu cat timp nu a expirat durata
    time_t start = time(NULL);
    while (time(NULL) - start < durata) {
        rc = send(sockfd, buffer, sizeof(buffer), 0);
        if (rc < 0) break;
    }

    printf("Gata. Inchid conexiunea.\n");
    close(sockfd);
    return 0;
}
