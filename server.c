#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <errno.h>

#define PORT 8080
#define BACKLOG 5
#define BUFFER_SIZE 4096
#define HTML_BUFFER_SIZE 8192
/* Invia tutti i byte: restituisce 0 se riesce, -1 in caso di errore. */
static int send_all(int socket_fd, const char *dati, size_t lunghezza)
{
    size_t totale = 0;

    while (totale < lunghezza) {
        ssize_t inviati = send(socket_fd, dati + totale,
                               lunghezza - totale, MSG_NOSIGNAL);

        if (inviati < 0) {
            if (errno == EINTR) {
                continue;  /* Chiamata interrotta: riprova dallo stesso punto. */
            }
            return -1;
        }

        if (inviati == 0) {
            errno = EIO;
            return -1;  /* Nessun progresso: evita un ciclo infinito. */
        }

        totale += (size_t)inviati;
    }

    return 0;
}
int main(void)
{
    int server_socket;
    int client_socket;
    char request[BUFFER_SIZE];
    char header[BUFFER_SIZE];
    char html[HTML_BUFFER_SIZE];
    ssize_t bytes_received;
    size_t html_length;
    int header_length;
    FILE *html_file;
    struct sockaddr_in server_address = {0};

    /* Crea il socket TCP di ascolto. */
    server_socket = socket(AF_INET, SOCK_STREAM, 0);

    if (server_socket == -1) {
        perror("socket");
        return 1;
    }

    /* Prepara l'indirizzo IPv4 del server. */
    server_address.sin_family = AF_INET;
    server_address.sin_addr.s_addr = htonl(INADDR_ANY);
    server_address.sin_port = htons(PORT);

    /* Associa il socket alla porta 8080. */
    if (bind(
            server_socket,
            (struct sockaddr *)&server_address,
            sizeof(server_address)
        ) == -1) {
        perror("bind");
        close(server_socket);
        return 1;
    }

    /* Mette il socket in ascolto. */
    if (listen(server_socket, BACKLOG) == -1) {
        perror("listen");
        close(server_socket);
        return 1;
    }

    printf("Server listening on port %d\n", PORT);
    printf("Press Ctrl+C to stop the server.\n");

    while (1) {
        printf("\nWaiting for a client...\n");

        /* Accetta una nuova connessione. */
        client_socket = accept(server_socket, NULL, NULL);

        if (client_socket == -1) {
            perror("accept");
            continue;
        }

        printf("Client connected successfully\n");

        /* Riceve la richiesta HTTP. */
        bytes_received = recv(
            client_socket,
            request,
            sizeof(request) - 1,
            0
        );

        if (bytes_received == -1) {
            perror("recv");
            close(client_socket);
            continue;
        }

        if (bytes_received == 0) {
            printf("The client closed the connection without sending data\n");
            close(client_socket);
            continue;
        }

        request[bytes_received] = '\0';

        printf("\nHTTP request received:\n\n");
        printf("%s\n", request);
        char percorso[256];

/* Esempio: da "GET /prova HTTP/1.1" estrae "/prova". */
if (sscanf(request, "%*s %255s", percorso) != 1) {
    close(client_socket);
    continue;
}

/* Solo questi due percorsi portano alla nostra pagina. */
if (strcmp(percorso, "/") != 0 &&
    strcmp(percorso, "/index.html") != 0) {

    const char risposta_404[] =
        "HTTP/1.1 404 Not Found\r\n"
        "Content-Length: 0\r\n"
        "Connection: close\r\n"
        "\r\n";

                if (send_all(client_socket, risposta_404, sizeof(risposta_404) - 1) == -1) {
                perror("send 404");
            }

            close(client_socket);
            continue;
        }

        /*
         * Apre index.html in modalità di lettura binaria.
         * Il file deve trovarsi nella cartella dalla quale
         * viene avviato il server.
         */
        html_file = fopen("index.html", "rb");

        if (html_file == NULL) {
            perror("fopen");
            close(client_socket);
            continue;
        }

        /* Legge il contenuto del file nel buffer html. */
        html_length = fread(
            html,
            1,
            sizeof(html),
            html_file
        );

        if (ferror(html_file)) {
            perror("fread");
            fclose(html_file);
            close(client_socket);
            continue;
        }

        fclose(html_file);

        /* Costruisce le intestazioni della risposta HTTP. */
        header_length = snprintf(
            header,
            sizeof(header),
            "HTTP/1.1 200 OK\r\n"
            "Content-Type: text/html; charset=UTF-8\r\n"
            "Content-Length: %zu\r\n"
            "Connection: close\r\n"
            "\r\n",
            html_length
        );

        /* Invia prima le intestazioni HTTP. */
        /* snprintf() può segnalare un errore o un'intestazione troppo lunga. */
if (header_length < 0 || (size_t)header_length >= sizeof(header)) {
    fprintf(stderr, "Impossibile costruire le intestazioni HTTP\n");
    close(client_socket);
    continue;
}

if (send_all(client_socket, header, (size_t)header_length) == -1) {
    perror("send header");
    close(client_socket);
    continue;
}

if (send_all(client_socket, html, html_length) == -1) {
    perror("send html");
    close(client_socket);
    continue;
}

        printf("index.html sent successfully\n");

        close(client_socket);
    }

    close(server_socket);

    return 0;
}