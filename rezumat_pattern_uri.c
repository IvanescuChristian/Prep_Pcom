// === FISA DE REZUMAT PENTRU PARTIAL ===
//
// Cele 5 subiecte se reduc la combinatii de aceste pattern-uri.
// Daca stii fiecare pattern, le compui in functie de enunt.

// ============================================================
// PATTERN 1: SOCKET UDP (Lab 5, Lab 6)
// ============================================================
// Server:
//   socket(AF_INET, SOCK_DGRAM, 0)   <-- SOCK_DGRAM = UDP
//   bind(sockfd, &serv_addr, ...)     <-- leaga la port
//   recvfrom(sockfd, &buf, len, 0, &client_addr, &clen)  <-- primeste + afla cine a trimis
//   sendto(sockfd, &buf, len, 0, &client_addr, clen)     <-- trimite inapoi
//
// Client:
//   socket(AF_INET, SOCK_DGRAM, 0)
//   sendto(sockfd, &buf, len, 0, &serv_addr, slen)
//   recvfrom(sockfd, &buf, len, 0, NULL, NULL)   <-- NULL = nu ne intereseaza cine raspunde
//
// NU avem connect/listen/accept la UDP!
// Identificam clientii prin ntohs(client_addr.sin_port)

// ============================================================
// PATTERN 2: SOCKET TCP (Lab 7, Lab 8)
// ============================================================
// Server:
//   socket(AF_INET, SOCK_STREAM, 0)   <-- SOCK_STREAM = TCP
//   setsockopt(listenfd, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(int))
//   bind(listenfd, &serv_addr, ...)
//   listen(listenfd, MAX_CONNECTIONS)
//   connfd = accept(listenfd, &cli_addr, &cli_len)   <-- returneaza fd NOU
//   recv(connfd, buf, len, 0)    <-- citim de pe connfd, NU de pe listenfd!
//   send(connfd, buf, len, 0)
//
// Client:
//   socket(AF_INET, SOCK_STREAM, 0)
//   connect(sockfd, &serv_addr, sizeof(serv_addr))
//   send(sockfd, buf, len, 0)
//   recv(sockfd, buf, len, 0)

// ============================================================
// PATTERN 3: SEND_ALL / RECV_ALL (Lab 7)
// ============================================================
// TCP e flux de octeti. Un send() poate trimite partial.
// Un recv() poate primi partial. Facem loop:
//
// int recv_all(int sockfd, void *buffer, size_t len) {
//   size_t bytes_received = 0;
//   char *buff = (char *)buffer;
//   while (bytes_received < len) {
//     ssize_t rc = recv(sockfd, buff + bytes_received, len - bytes_received, 0);
//     if (rc == 0) return 0;     // conexiune inchisa
//     if (rc < 0) return -1;     // eroare
//     bytes_received += rc;
//   }
//   return bytes_received;
// }
//
// send_all e identic dar cu send() in loc de recv()

// ============================================================
// PATTERN 4: POLL (Lab 7, Lab 8)
// ============================================================
// struct pollfd fds[MAX];
// fds[0].fd = STDIN_FILENO;   fds[0].events = POLLIN;
// fds[1].fd = listenfd;       fds[1].events = POLLIN;
// int num = 2;
//
// while (1) {
//   poll(fds, num, -1);        // -1 = asteapta la infinit
//
//   if (fds[0].revents & POLLIN) { /* citim de la tastatura */ }
//   if (fds[1].revents & POLLIN) { /* accept() client nou */ }
//   for (int i = 2; i < num; i++) {
//     if (fds[i].revents & POLLIN) { /* date de la client i */ }
//   }
// }
//
// Adaugare fd nou:   fds[num].fd = newfd; fds[num].events = POLLIN; num++;
// Stergere fd:       for(j=i; j<num-1; j++) fds[j]=fds[j+1]; num--; i--;

// ============================================================
// PATTERN 5: TIMERFD (Lab 7 task3, Lab 8)
// ============================================================
// #include <sys/timerfd.h>
//
// int timerfd = timerfd_create(CLOCK_MONOTONIC, 0);
//
// struct itimerspec spec;
// memset(&spec, 0, sizeof(spec));
// spec.it_value.tv_sec = 1;      // prima expirare dupa 1s
// spec.it_interval.tv_sec = 1;   // apoi la fiecare 1s
// timerfd_settime(timerfd, 0, &spec, NULL);
//
// // In poll:
// fds[X].fd = timerfd;
// fds[X].events = POLLIN;
//
// // Cand poll semnaleaza POLLIN pe timerfd:
// uint64_t expirations;
// read(timerfd, &expirations, sizeof(expirations));  // OBLIGATORIU!
// // Fara read(), poll se deblocheaza instant la infinit

// ============================================================
// PATTERN 6: TIMEOUT PE RECV UDP (Lab 6)
// ============================================================
// struct timeval timeout;
// timeout.tv_sec = 0;
// timeout.tv_usec = 250000;  // 250ms
// setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
//
// rc = recvfrom(sockfd, &buf, len, 0, NULL, NULL);
// if (rc < 0) {
//   if (errno == EWOULDBLOCK || errno == EAGAIN) {
//     // TIMEOUT -> retrimitem
//   } else {
//     // eroare reala
//   }
// } else {
//   // am primit date -> procesam
// }

// ============================================================
// PATTERN 7: FEREASTRA GLISANTA (Lab 5)
// ============================================================
// 1. Citim tot fisierul in coada (queue_enq)
// 2. Trimitem primele W pachete (queue_deq + sendto)
// 3. La fiecare ACK: in_flight--, daca mai sunt pachete: queue_deq + sendto + in_flight++
// 4. Cand in_flight == 0 si coada e goala -> gata
//
// BDP = bandwidth * delay
// window_size = BDP / datagram_size

// ============================================================
// PATTERN 8: HTTP (Lab 9)
// ============================================================
// int sockfd = open_connection(ip, port, AF_INET, SOCK_STREAM, 0);
//
// // GET:
// char *msg = compute_get_request(host, url, query, cookies, count);
//
// // POST:
// char *body[] = {"username=student&password=student"};
// char *msg = compute_post_request(host, url, "application/x-www-form-urlencoded",
//                                  body, 1, cookies, count);
//
// send_to_server(sockfd, msg);
// char *resp = receive_from_server(sockfd);
//
// // Parsare cookie:
// char *start = strstr(resp, "Set-Cookie: ");
// start += 12;
// char *end = strchr(start, ';');
// strncpy(cookie_buf, start, end - start);
//
// free(msg); free(resp); close_connection(sockfd);
// // CONEXIUNE NOUA pentru fiecare request!

// ============================================================
// STRUCTURI IMPORTANTE
// ============================================================
//
// struct sockaddr_in {
//   sa_family_t sin_family;     // AF_INET
//   in_port_t sin_port;         // htons(PORT)
//   struct in_addr sin_addr;    // .s_addr = INADDR_ANY sau inet_pton()
// };
//
// struct chat_packet {   // Lab 7
//   uint16_t len;
//   char message[MSG_MAXSIZE + 1];
// };
//
// struct seq_udp {       // Lab 5, 6
//   int seq;
//   int len;
//   char payload[MAX_SIZE];
// };
//
// struct pollfd {
//   int fd;
//   short events;    // POLLIN
//   short revents;   // verificat dupa poll()
// };
