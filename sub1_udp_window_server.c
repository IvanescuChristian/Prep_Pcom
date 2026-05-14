// === SUBIECTUL 1 (Lab 5 - UDP Fereastra Glisanta) - SERVER ===
//
// LOGICA:
// Serverul e simplu: sta in recvfrom() blocant, primeste o datagrama,
// scrie payload-ul in fisier, apoi trimite ACK-ul inapoi la adresa
// clientului pe care a extras-o din recvfrom.
//
// Adresa clientului (IP + port) vine automat din parametrul client_addr
// al lui recvfrom(). O folosim ca destinatie pentru sendto() al ACK-ului.
//
// Cand primeste un pachet cu len == 0, stie ca fisierul s-a terminat.
// Tot trimite ACK pentru acel pachet, ca clientul sa stie ca a ajuns.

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
#include <sys/uio.h>
#include <unistd.h>

#include "common.h"
#include "utils.h"

#define SAVED_FILENAME "received_file.bin"

// Primeste un fisier pachet cu pachet si il salveaza pe disk.
//
// Structura din schelet: struct seq_udp are campurile:
//   int seq    - numarul de secventa (nu il folosim la lab 5 simplu)
//   int len    - cati bytes utili sunt in payload
//   char payload[MAX_SIZE] - datele efective
//
// La fiecare iteratie:
// 1. recvfrom() se deblocheaza cand vine o datagrama
//    - primim sizeof(struct seq_udp) bytes
//    - client_addr se completeaza automat cu IP-ul si portul clientului
// 2. Trimitem ACK = un int cu valoarea 0 inapoi la client_addr
// 3. Daca len == 0, fisierul s-a terminat, iesim din loop
// 4. Altfel, scriem payload-ul in fisier cu write()
void recv_a_file(int sockfd, char *filename) {
  int fd = open(filename, O_WRONLY | O_CREAT | O_TRUNC, 0644);
  DIE(fd < 0, "open");
  struct seq_udp p;

  while (1) {
    struct sockaddr_in client_addr;
    socklen_t clen = sizeof(client_addr);

    int rc = recvfrom(sockfd, &p, sizeof(struct seq_udp), 0,
                      (struct sockaddr *)&client_addr, &clen);
    DIE(rc < 0, "recvfrom");

    int ack = 0;
    rc = sendto(sockfd, &ack, sizeof(ack), 0,
                (struct sockaddr *)&client_addr, clen);
    DIE(rc < 0, "sendto");

    if (p.len == 0)
      break;

    write(fd, p.payload, p.len);
  }

  close(fd);
}

int main(void) {
  int sockfd;
  struct sockaddr_in servaddr;

  // Cream socket UDP
  sockfd = socket(AF_INET, SOCK_DGRAM, 0);
  DIE(sockfd < 0, "socket");

  // Permitem reutilizarea portului
  int enable = 1;
  setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(int));

  // Completam adresa serverului
  // INADDR_ANY = ascultam pe toate interfetele (0.0.0.0)
  memset(&servaddr, 0, sizeof(servaddr));
  servaddr.sin_family = AF_INET;
  servaddr.sin_addr.s_addr = INADDR_ANY;
  servaddr.sin_port = htons(PORT);

  // bind leaga socketul la portul ales
  // Fara bind, OS-ul nu stie sa redirecteze datagramele catre noi
  int rc = bind(sockfd, (const struct sockaddr *)&servaddr, sizeof(servaddr));
  DIE(rc < 0, "bind");

  recv_a_file(sockfd, SAVED_FILENAME);

  close(sockfd);
  return 0;
}
