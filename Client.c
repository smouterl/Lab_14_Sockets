/**********************************************
 * TCP banking client based on Bob Turney's
 * TCP sockets example (3/7/2024).
 ***********************************************/
#define _POSIX_C_SOURCE 200809L

#include <arpa/inet.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define SERVER_IP "127.0.0.1"
#define SERVER_PORT 1234
#define LINE_SIZE 256

static int connect_to_server(void)
{
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("socket");
        return -1;
    }

    struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_port = htons(SERVER_PORT)
    };
    if (inet_pton(AF_INET, SERVER_IP, &address.sin_addr) != 1) {
        fprintf(stderr, "Invalid server IP address\n");
        close(sock);
        return -1;
    }

    if (connect(sock, (struct sockaddr *)&address, sizeof(address)) < 0) {
        perror("connect");
        close(sock);
        return -1;
    }

    return sock;
}

static bool prompt(const char *message, char line[LINE_SIZE])
{
    for (;;) {
        fputs(message, stdout);
        fflush(stdout);
        if (fgets(line, LINE_SIZE, stdin) == NULL) {
            return false;
        }

        char *newline = strchr(line, '\n');
        if (newline != NULL) {
            if (newline != line && newline[-1] == '\r') {
                newline--;
            }
            *newline = '\0';
            return true;
        }
        if (feof(stdin) && strlen(line) < LINE_SIZE - 1) {
            return true;
        }

        int next;
        do {
            next = getchar();
        } while (next != '\n' && next != EOF);
        puts("Input is too long. Try again.");
    }
}

static bool exchange(FILE *server, const char *request, char response[LINE_SIZE])
{
    /* The socket sends requests. The stream buffers incoming response lines. */
    if (dprintf(fileno(server), "%s\n", request) < 0 ||
        fgets(response, LINE_SIZE, server) == NULL) {
        fputs("Connection to the server closed.\n", stderr);
        return false;
    }
    return true;
}

int main(void)
{
    signal(SIGPIPE, SIG_IGN);
    int sock = connect_to_server();
    if (sock < 0) {
        return EXIT_FAILURE;
    }

    FILE *server = fdopen(sock, "r");
    if (server == NULL) {
        perror("fdopen");
        close(sock);
        return EXIT_FAILURE;
    }

    char request[LINE_SIZE];
    char response[LINE_SIZE];
    int status = EXIT_SUCCESS;

    if (prompt("Enter account number: ", request)) {
        if (!exchange(server, request, response)) {
            status = EXIT_FAILURE;
        } else if (strcmp(response, "OK\n") != 0) {
            fputs(response, stderr);
            status = EXIT_FAILURE;
        } else {
            while (prompt("Enter command (withdraw <amount>, deposit <amount>, balance, exit): ", request)) {
                if (!exchange(server, request, response)) {
                    status = EXIT_FAILURE;
                    break;
                }
                fputs(response, stdout);
                if (strcmp(request, "exit") == 0) {
                    break;
                }
            }
        }
    }

    fclose(server);
    return status;
}
