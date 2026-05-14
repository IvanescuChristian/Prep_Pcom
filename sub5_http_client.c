// === SUBIECTUL 5 (Lab 9 - Client HTTP) - CLIENT ===
//
// LOGICA GENERALA:
// HTTP e text ASCII trimis peste TCP. Fiecare cerere si raspuns are un format
// fix definit de RFC. Functiile din schelet (helpers.c, requests.c) ne ajuta
// sa construim si sa trimitem aceste cereri.
//
// FLUX DE LUCRU:
// 1. open_connection() = face socket() + connect() la server
// 2. compute_*_request() = construieste string-ul cererii HTTP
// 3. send_to_server() = face write() pe socket
// 4. receive_from_server() = face read() pana primeste tot raspunsul
//    (detecteaza Content-Length din header si citeste exact atati octeti)
// 5. close_connection() = face close() pe socket
//
// Fiecare cerere HTTP necesita o conexiune TCP noua in aceasta implementare
// (din cauza headerului Connection: close).
//
// PARSAREA COOKIE-ULUI:
// Raspunsul vine ca un string C lung: header + "\r\n\r\n" + body.
// Cookie-ul e in header, pe o linie de forma:
//   Set-Cookie: connect.sid=abc123xyz; Path=/; HttpOnly
// Noi vrem doar "connect.sid=abc123xyz" (pana la primul ;).
//
// strstr(response, "Set-Cookie: ") gaseste inceputul liniei.
// Sarim 12 caractere (lungimea "Set-Cookie: ").
// strchr(cookie_start, ';') gaseste sfarsitul valorii cookie-ului.
// Copiem cu strncpy.

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <arpa/inet.h>
#include "helpers.h"
#include "requests.h"

int main(int argc, char *argv[]) {
    char *message;
    char *response;
    int sockfd;
    char *cookies[1];
    char *body_data[1];
    char cookie_buffer[256];

    // ====== PASUL 1: LOGIN ======
    // Deschidem conexiune TCP la server
    // open_connection face: socket(AF_INET, SOCK_STREAM, 0) + connect()
    sockfd = open_connection("3.248.203.233", 8080, AF_INET, SOCK_STREAM, 0);

    // Pregatim datele POST in format URL-encoded
    // Un array de stringuri, fiecare string e o pereche key=value
    // compute_post_request le concateneaza cu &
    body_data[0] = "username=student&password=student";

    // compute_post_request construieste:
    // POST /api/v1/auth/login HTTP/1.1\r\n
    // Host: 3.248.203.233\r\n
    // Connection: close\r\n
    // Content-Type: application/x-www-form-urlencoded\r\n
    // Content-Length: 32\r\n
    // \r\n
    // username=student&password=student
    message = compute_post_request("3.248.203.233", "/api/v1/auth/login",
              "application/x-www-form-urlencoded", body_data, 1, NULL, 0);

    // send_to_server face write() in loop pana trimite tot
    send_to_server(sockfd, message);

    // receive_from_server citeste header-ul, extrage Content-Length,
    // apoi citeste exact atati octeti din body
    response = receive_from_server(sockfd);
    printf("=== LOGIN ===\n%s\n\n", response);

    // Extragem cookie-ul din raspuns
    // Cautam "Set-Cookie: " in header
    memset(cookie_buffer, 0, sizeof(cookie_buffer));
    char *cookie_start = strstr(response, "Set-Cookie: ");
    if (cookie_start) {
        // Sarim peste textul "Set-Cookie: " (12 caractere)
        cookie_start += 12;
        // Gasim sfarsitul valorii cookie-ului (la primul ;)
        char *cookie_end = strchr(cookie_start, ';');
        if (cookie_end) {
            strncpy(cookie_buffer, cookie_start, cookie_end - cookie_start);
            cookie_buffer[cookie_end - cookie_start] = '\0';
            cookies[0] = cookie_buffer;
        }
    }

    // Eliberam memoria alocata de compute_post_request si receive_from_server
    free(message);
    free(response);
    // Inchidem conexiunea TCP
    close_connection(sockfd);

    // ====== PASUL 2: GET WEATHER KEY ======
    // Deschidem o conexiune noua (HTTP nu pastreaza starea intre cereri)
    sockfd = open_connection("3.248.203.233", 8080, AF_INET, SOCK_STREAM, 0);

    // compute_get_request construieste:
    // GET /api/v1/weather/key HTTP/1.1\r\n
    // Host: 3.248.203.233\r\n
    // Connection: close\r\n
    // Cookie: connect.sid=abc123xyz\r\n
    // \r\n
    message = compute_get_request("3.248.203.233", "/api/v1/weather/key",
              NULL, cookies, 1);
    send_to_server(sockfd, message);
    response = receive_from_server(sockfd);
    printf("=== WEATHER KEY ===\n%s\n\n", response);

    free(message);
    free(response);
    close_connection(sockfd);

    // ====== PASUL 3: LOGOUT ======
    sockfd = open_connection("3.248.203.233", 8080, AF_INET, SOCK_STREAM, 0);

    // Trimitem cookie-ul si la logout pentru ca serverul sa stie
    // cine se delogheaza
    message = compute_get_request("3.248.203.233", "/api/v1/auth/logout",
              NULL, cookies, 1);
    send_to_server(sockfd, message);
    response = receive_from_server(sockfd);
    printf("=== LOGOUT ===\n%s\n\n", response);

    free(message);
    free(response);
    close_connection(sockfd);

    return 0;
}
