// === SUBIECTUL 3 (Lab 7 TCP Banking) - common.h ===
// Acest fisier defineste structura pachetului si functiile send_all/recv_all
// care rezolva problema fragmentarii TCP.
//
// TCP e un flux de octeti, nu de mesaje. Un singur send() poate sa nu trimita
// tot bufferul, iar un singur recv() poate sa primeasca doar o parte din date.
// De aceea, send_all si recv_all fac loop-uri pana cand exact len octeti
// au fost trimisi/primiti.

#ifndef COMMON_H
#define COMMON_H

#include <stdint.h>
#include <stddef.h>
#include <sys/socket.h>

#define MSG_MAXSIZE 1024

struct chat_packet {
  uint16_t len;
  char message[MSG_MAXSIZE + 1];
};

// Primeste exact len octeti din socket.
// Returneaza numarul total de octeti cititi, 0 daca conexiunea s-a inchis,
// sau -1 la eroare.
//
// Logica: tinem un contor bytes_received care porneste de la 0.
// Cat timp nu am primit tot, chemam recv() care ne da cati octeti poate.
// Daca recv intoarce 0, celalalt capat a inchis conexiunea.
// Daca intoarce -1, avem eroare.
// Altfel, adunam la contor si continuam de unde am ramas in buffer.
int recv_all(int sockfd, void *buffer, size_t len) {
  size_t bytes_received = 0;
  char *buff = (char *)buffer;
  while (bytes_received < len) {
    ssize_t rc = recv(sockfd, buff + bytes_received, len - bytes_received, 0);
    if (rc == 0) {
      return 0;
    }
    if (rc < 0) {
      return -1;
    }
    bytes_received += rc;
  }
  return bytes_received;
}

// Trimite exact len octeti pe socket.
// Returneaza numarul total de octeti trimisi sau -1 la eroare.
//
// Logica identica: send() poate trimite mai putini octeti decat am cerut.
// Continuam de unde am ramas pana cand tot bufferul a plecat.
int send_all(int sockfd, void *buffer, size_t len) {
  size_t bytes_sent = 0;
  char *buff = (char *)buffer;
  while (bytes_sent < len) {
    ssize_t rc = send(sockfd, buff + bytes_sent, len - bytes_sent, 0);
    if (rc < 0) {
      return -1;
    }
    bytes_sent += rc;
  }
  return bytes_sent;
}

#endif
