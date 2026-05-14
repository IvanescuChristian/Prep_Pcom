// === SUBIECTUL 4 (Lab 8 - TCP Throughput Meter) - SERVER ===
//
// LOGICA GENERALA:
// Acest server masoara throughput-ul unui client TCP. Accepta un singur
// client, primeste date continuu si la fiecare secunda afiseaza cati
// Mbps a primit.
//
// TIMERFD:
// timerfd_create() creeaza un file descriptor special care se comporta
// ca un ceas. Cand setam un interval cu timerfd_settime(), descriptorul
// devine "citibil" (POLLIN) la fiecare expirare. Daca facem read() pe el,
// primim un uint64_t care spune de cate ori a expirat de la ultimul read.
//
// ESTE OBLIGATORIU sa facem read() pe timerfd cand poll semnaleaza POLLIN,
// altfel timerfd-ul ramane in starea "citibil" si poll() se va debloca
// instant in iteratia urmatoare fara sa astepte o noua expirare.
//
// POLL CU 3 DESCRIPTORI:
// - fds[0] = STDIN - pentru comanda EXIT
// - fds[1] = connfd - socketul clientului (datele primite)
// - fds[2] = timerfd - expira la fiecare secunda
//
// FORMULA THROUGHPUT:
// bytes * 8 / 1000000.0 = Mbps
// (inmultim cu 8 ca sa convertim octeti in biti, impartim la 10^6 pentru mega)

#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/timerfd.h>
#include <sys/types.h>
#include <unistd.h>

#define DIE(assertion, call_description) \
  do { if (assertion) { perror(call_description); exit(EXIT_FAILURE); } } while(0)

int main(int argc, char *argv[]) {
    if (argc != 2) {
        printf("Usage: %s PORT\n", argv[0]);
        return 1;
    }

    uint16_t port = atoi(argv[1]);

    // Socket TCP
    int listenfd = socket(AF_INET, SOCK_STREAM, 0);
    DIE(listenfd < 0, "socket");

    int enable = 1;
    setsockopt(listenfd, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(int));

    struct sockaddr_in serv_addr;
    memset(&serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(port);
    serv_addr.sin_addr.s_addr = INADDR_ANY;

    int rc = bind(listenfd, (struct sockaddr *)&serv_addr, sizeof(serv_addr));
    DIE(rc < 0, "bind");

    rc = listen(listenfd, 1);
    DIE(rc < 0, "listen");

    printf("Astept client...\n");

    // Acceptam un singur client
    struct sockaddr_in cli_addr;
    socklen_t cli_len = sizeof(cli_addr);
    int connfd = accept(listenfd, (struct sockaddr *)&cli_addr, &cli_len);
    DIE(connfd < 0, "accept");
    printf("Client conectat.\n");

    // Cream timerfd-ul
    // CLOCK_MONOTONIC = ceas care nu e afectat de schimbari de ora
    // 0 = fara flaguri speciale
    int timerfd = timerfd_create(CLOCK_MONOTONIC, 0);
    DIE(timerfd < 0, "timerfd_create");

    // Configuram timer-ul sa expire la fiecare 1 secunda
    // it_value = prima expirare (dupa 1 secunda)
    // it_interval = intervalul de repetitie (la fiecare secunda)
    struct itimerspec spec;
    memset(&spec, 0, sizeof(spec));
    spec.it_value.tv_sec = 1;
    spec.it_interval.tv_sec = 1;
    timerfd_settime(timerfd, 0, &spec, NULL);

    // Configuram poll pe 3 descriptori
    struct pollfd fds[3];
    fds[0].fd = STDIN_FILENO;
    fds[0].events = POLLIN;
    fds[1].fd = connfd;
    fds[1].events = POLLIN;
    fds[2].fd = timerfd;
    fds[2].events = POLLIN;

    long long bytes_in_interval = 0;
    long long total_bytes = 0;
    int seconds = 0;
    char buffer[4096];

    while (1) {
        rc = poll(fds, 3, -1);
        DIE(rc < 0, "poll");

        // Verificam STDIN
        if (fds[0].revents & POLLIN) {
            char cmd[256];
            if (fgets(cmd, sizeof(cmd), stdin)) {
                if (strncmp(cmd, "EXIT", 4) == 0)
                    break;
            }
        }

        // Verificam socketul clientului - primim date
        // recv() returneaza cati octeti a primit
        // Nu ne intereseaza continutul, doar cantitatea
        // Daca returneaza 0, clientul s-a deconectat
        if (fds[1].revents & POLLIN) {
            int bytes = recv(connfd, buffer, sizeof(buffer), 0);
            if (bytes <= 0) {
                if (seconds > 0) {
                    double avg = (total_bytes * 8.0) / (seconds * 1000000.0);
                    printf("Throughput mediu: %.2f Mbps\n", avg);
                }
                printf("Client deconectat.\n");
                break;
            }
            bytes_in_interval += bytes;
            total_bytes += bytes;
        }

        // Verificam timerfd - a trecut 1 secunda
        // OBLIGATORIU: citim uint64_t din timerfd pentru a-l reseta
        // Valoarea citita = de cate ori a expirat de la ultimul read
        if (fds[2].revents & POLLIN) {
            uint64_t expirations;
            read(timerfd, &expirations, sizeof(expirations));
            seconds++;

            double throughput = (bytes_in_interval * 8.0) / 1000000.0;
            printf("[t=%d] Throughput: %.2f Mbps\n", seconds, throughput);
            bytes_in_interval = 0;
        }
    }

    close(connfd);
    close(timerfd);
    close(listenfd);
    return 0;
}
