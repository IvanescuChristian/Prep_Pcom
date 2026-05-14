// === SUBIECTUL 5 (Lab 9) - requests.c completat ===
//
// Aceste doua functii construiesc cereri HTTP ca string-uri C.
// compute_message() din helpers.h face strcat(message, line) + strcat(message, "\r\n")
// adica adauga o linie la cerere urmata de CRLF.
//
// FORMAT GET:
// GET /cale HTTP/1.1\r\n
// Host: ip\r\n
// Connection: close\r\n
// Cookie: valoare\r\n      (optional, doar daca avem cookies)
// \r\n                     (linie goala = sfarsitul headerului)
//
// FORMAT POST:
// POST /cale HTTP/1.1\r\n
// Host: ip\r\n
// Connection: close\r\n
// Content-Type: application/x-www-form-urlencoded\r\n
// Content-Length: 32\r\n
// Cookie: valoare\r\n      (optional)
// \r\n
// username=student&password=student    (body-ul = datele efective)

#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <arpa/inet.h>
#include "helpers.h"
#include "requests.h"

char *compute_get_request(char *host, char *url, char *query_params,
                            char **cookies, int cookies_count)
{
    char *message = calloc(BUFLEN, sizeof(char));
    char *line = calloc(LINELEN, sizeof(char));

    // Linia de start: GET /cale?params HTTP/1.1
    if (query_params != NULL) {
        sprintf(line, "GET %s?%s HTTP/1.1", url, query_params);
    } else {
        sprintf(line, "GET %s HTTP/1.1", url);
    }
    compute_message(message, line);

    // Host header
    sprintf(line, "Host: %s", host);
    compute_message(message, line);

    // Connection: close face ca serverul sa inchida conexiunea dupa raspuns
    // Fara el, receive_from_server s-ar putea bloca
    sprintf(line, "Connection: close");
    compute_message(message, line);

    // Cookie header (optional)
    // Formatul: Cookie: cheie1=val1; cheie2=val2
    if (cookies != NULL) {
        strcpy(line, "Cookie: ");
        for (int i = 0; i < cookies_count; i++) {
            strcat(line, cookies[i]);
            if (i != cookies_count - 1) {
                strcat(line, "; ");
            }
        }
        compute_message(message, line);
    }

    // Linie goala = sfarsitul headerului
    compute_message(message, "");

    free(line);
    return message;
}

char *compute_post_request(char *host, char *url, char* content_type,
                            char **body_data, int body_data_fields_count,
                            char **cookies, int cookies_count)
{
    char *message = calloc(BUFLEN, sizeof(char));
    char *line = calloc(LINELEN, sizeof(char));
    char *body_data_buffer = calloc(LINELEN, sizeof(char));

    // Linia de start: POST /cale HTTP/1.1
    sprintf(line, "POST %s HTTP/1.1", url);
    compute_message(message, line);

    // Host
    sprintf(line, "Host: %s", host);
    compute_message(message, line);

    // Connection
    sprintf(line, "Connection: close");
    compute_message(message, line);

    // Construim body-ul din array-ul de stringuri
    // body_data[0] = "username=student&password=student"
    // Daca sunt mai multe elemente, le concatenam cu &
    for (int i = 0; i < body_data_fields_count; i++) {
        strcat(body_data_buffer, body_data[i]);
        if (i != body_data_fields_count - 1) {
            strcat(body_data_buffer, "&");
        }
    }

    // Content-Type spune serverului cum sa interpreteze datele
    sprintf(line, "Content-Type: %s", content_type);
    compute_message(message, line);

    // Content-Length e OBLIGATORIU la POST
    // Spune serverului cati octeti sa citeasca din body
    sprintf(line, "Content-Length: %d", (int)strlen(body_data_buffer));
    compute_message(message, line);

    // Cookie header (optional)
    if (cookies != NULL) {
        strcpy(line, "Cookie: ");
        for (int i = 0; i < cookies_count; i++) {
            strcat(line, cookies[i]);
            if (i != cookies_count - 1) {
                strcat(line, "; ");
            }
        }
        compute_message(message, line);
    }

    // Linie goala = sfarsitul headerului
    compute_message(message, "");

    // Body-ul vine dupa linia goala, FARA \r\n la sfarsit
    strcat(message, body_data_buffer);

    free(line);
    free(body_data_buffer);
    return message;
}
