// === SUBIECTUL 1 (Lab 5 - UDP Fereastra Glisanta) - CLIENT ===
//
// LOGICA GENERALA:
// Clientul citeste un fisier in bucati de 1024 bytes, impacheteaza fiecare
// bucata intr-un struct seq_udp si o pune in coada (queue.h din schelet).
// Apoi trimite window_size pachete deodata si la fiecare ACK primit,
// scoate un pachet nou din coada si il trimite.
//
// CALCULUL FERESTREI:
// BDP = bandwidth * delay = 10 Mbps * 5ms
//     = 10 * 10^6 bits/s * 5 * 10^-3 s = 50000 bits = 6250 bytes
// window_size = BDP / datagram_size = 6250 / 1500 = ~4 datagrame
// Avem 2 link-uri identice, luam minimul => tot 4.

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <time.h>

#include "common.h"
#include "queue.h"
#include "utils.h"

#define SENT_FILENAME "file.bin"
#define SERVER_IP "172.16.0.100"

queue datagram_queue;

// Aceasta functie implementeaza trimiterea cu fereastra glisanta.
//
// Pasul 1: Citim tot fisierul si punem bucatile in coada.
//   - Alocam dinamic un struct seq_udp pentru fiecare bucata
//   - read() ne da maxim sizeof(d->payload) = 1024 bytes
//   - Cand read() returneaza 0, am ajuns la sfarsitul fisierului
//   - Punem si pachetul cu len=0 ca marcaj de final
//
// Pasul 2: Trimitem primele window_size pachete.
//   - Scoatem din coada cu queue_deq(), trimitem cu sendto()
//   - Tinem un contor in_flight cu cate pachete sunt pe drum
//   - Eliberam memoria pachetului extras (a fost alocat cu malloc)
//
// Pasul 3: Loop principal - la fiecare ACK, glisam fereastra.
//   - recvfrom() blocant asteapta un ACK de la server
//   - Cand vine, decrementam in_flight
//   - Daca mai avem pachete in coada, scoatem unul si il trimitem
//   - Cand in_flight ajunge la 0 si coada e goala, am terminat
void send_file_window(int sockfd, struct sockaddr_in server_address,
                      char *filename) {
  int fd = open(filename, O_RDONLY);
  DIE(fd < 0, "open");
  int rc;

  // BDP = 10Mbps * 5ms = 6250 bytes. 6250 / 1500 = ~4
  int window_size = 4;

  // Pasul 1: citim tot fisierul si populam coada
  while (1) {
    struct seq_udp *d = malloc(sizeof(struct seq_udp));
    DIE(d == NULL, "malloc");
    int n = read(fd, d->payload, sizeof(d->payload));
    DIE(n < 0, "read");
    d->len = n;

    queue_enq(datagram_queue, d);

    if (n == 0)
      break;
  }

  // Pasul 2: trimitem primele window_size pachete
  int in_flight = 0;
  while (in_flight < window_size && !queue_empty(datagram_queue)) {
    struct seq_udp *t = queue_deq(datagram_queue);
    rc = sendto(sockfd, t, sizeof(struct seq_udp), 0,
                (struct sockaddr *)&server_address, sizeof(server_address));
    DIE(rc < 0, "sendto");
    free(t);
    in_flight++;
  }

  // Pasul 3: la fiecare ACK, glisam fereastra
  while (in_flight > 0) {
    int ack;
    rc = recvfrom(sockfd, &ack, sizeof(ack), 0, NULL, NULL);
    DIE(rc < 0, "recvfrom");
    in_flight--;

    if (!queue_empty(datagram_queue)) {
      struct seq_udp *t = queue_deq(datagram_queue);
      rc = sendto(sockfd, t, sizeof(struct seq_udp), 0,
                  (struct sockaddr *)&server_address, sizeof(server_address));
      DIE(rc < 0, "sendto");
      free(t);
      in_flight++;
    }
  }

  close(fd);
}

int main(void) {
  struct sockaddr_in servaddr;
  int sockfd, rc;

  datagram_queue = queue_create();

  // SOCK_DGRAM = socket UDP
  sockfd = socket(AF_INET, SOCK_DGRAM, 0);
  DIE(sockfd < 0, "socket");

  // Completam adresa serverului
  memset(&servaddr, 0, sizeof(servaddr));
  servaddr.sin_family = AF_INET;
  servaddr.sin_port = htons(PORT);
  rc = inet_aton(SERVER_IP, &servaddr.sin_addr);
  DIE(rc == 0, "inet_aton");

  send_file_window(sockfd, servaddr, SENT_FILENAME);

  close(sockfd);
  return 0;
}
