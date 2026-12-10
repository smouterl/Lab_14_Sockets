/**********************************************
 * TCP banking server based on Bob Turney's
 * TCP sockets example (3/7/2024).
 ***********************************************/
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <limits.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define SERVER_PORT 1234
#define LINE_SIZE 256
#define MAX_ACCOUNTS 100
#define LOG_PATH "transaction_log.txt"
#define CENTS_PER_DOLLAR 100
#define INITIAL_BALANCE_CENTS (1000 * CENTS_PER_DOLLAR)

typedef struct {
    int number;
    long long balance_cents;
} Account;

static Account accounts[MAX_ACCOUNTS];
static size_t account_count;

static Account *select_account(int number)
{
    for (size_t i = 0; i < account_count; i++) {
        if (accounts[i].number == number) {
            return &accounts[i];
        }
    }

    if (account_count == MAX_ACCOUNTS) {
        return NULL;
    }

    Account *account = &accounts[account_count++];
    *account = (Account){.number = number, .balance_cents = INITIAL_BALANCE_CENTS};
    return account;
}

static bool read_line(FILE *client, char line[LINE_SIZE])
{
    if (fgets(line, LINE_SIZE, client) == NULL) {
        return false;
    }

    char *newline = strchr(line, '\n');
    if (newline == NULL) {
        return false;
    }
    *newline = '\0';
    return true;
}

static bool parse_amount(const char *text, long long *amount)
{
    if (text[strspn(text, "0123456789.")] != '\0') {
        return false;
    }

    char *fraction;
    errno = 0;
    long long dollars = strtoll(text, &fraction, 10);
    if (errno == ERANGE || dollars > LLONG_MAX / CENTS_PER_DOLLAR) {
        return false;
    }

    long long cents = 0;
    if (*fraction == '.') {
        fraction++;
        size_t digits = strlen(fraction);
        if (digits == 0 || digits > 2 || strspn(fraction, "0123456789") != digits) {
            return false;
        }
        cents = strtoll(fraction, NULL, 10) * (digits == 1 ? 10 : 1);
    }

    if (dollars == LLONG_MAX / CENTS_PER_DOLLAR && cents > LLONG_MAX % CENTS_PER_DOLLAR) {
        return false;
    }

    *amount = dollars * CENTS_PER_DOLLAR + cents;
    return *amount > 0;
}

static bool log_transaction(int account_number, const char *action,
                            long long amount, long long balance)
{
    time_t now = time(NULL);
    struct tm local_time;
    char timestamp[64];
    if (now == (time_t)-1 || localtime_r(&now, &local_time) == NULL ||
        strftime(timestamp, sizeof(timestamp), "%a %b %e %H:%M:%S %Y", &local_time) == 0) {
        fputs("Could not format the transaction timestamp.\n", stderr);
        return false;
    }

    FILE *log = fopen(LOG_PATH, "a");
    if (log == NULL) {
        perror(LOG_PATH);
        return false;
    }

    int written = fprintf(log, "%s\n - Account: %d - %s of $%lld.%02lld successful. "
                          "New balance: $%lld.%02lld\n",
                          timestamp, account_number, action,
                          amount / CENTS_PER_DOLLAR, amount % CENTS_PER_DOLLAR,
                          balance / CENTS_PER_DOLLAR, balance % CENTS_PER_DOLLAR);
    int closed = fclose(log);
    if (written < 0 || closed == EOF) {
        perror(LOG_PATH);
        return false;
    }

    return true;
}

static int process_transaction(int sock, Account *account, char *line)
{
    const char *action = strtok(line, " \t");
    if (action == NULL) {
        return dprintf(sock, "Invalid command.\n");
    }

    bool withdrawing = strcmp(action, "withdraw") == 0;
    if (!withdrawing && strcmp(action, "deposit") != 0) {
        return dprintf(sock, "Invalid command.\n");
    }

    const char *amount_text = strtok(NULL, " \t");
    long long amount;
    if (amount_text == NULL || strtok(NULL, " \t") != NULL ||
        !parse_amount(amount_text, &amount)) {
        return dprintf(sock, "Enter a positive amount with up to two decimal places.\n");
    }

    if (withdrawing && amount > account->balance_cents) {
        return dprintf(sock, "Insufficient funds. Current balance: $%lld.%02lld\n",
                       account->balance_cents / CENTS_PER_DOLLAR,
                       account->balance_cents % CENTS_PER_DOLLAR);
    }
    if (!withdrawing && amount > LLONG_MAX - account->balance_cents) {
        return dprintf(sock, "Deposit exceeds the maximum balance.\n");
    }

    const char *transaction = withdrawing ? "Withdrawal" : "Deposit";
    long long new_balance = account->balance_cents + (withdrawing ? -amount : amount);
    if (!log_transaction(account->number, transaction, amount, new_balance)) {
        return dprintf(sock, "Transaction could not be logged. Try again.\n");
    }

    account->balance_cents = new_balance;
    return dprintf(sock, "%s of $%lld.%02lld successful. New balance: $%lld.%02lld\n",
                   transaction, amount / CENTS_PER_DOLLAR,
                   amount % CENTS_PER_DOLLAR, account->balance_cents / CENTS_PER_DOLLAR,
                   account->balance_cents % CENTS_PER_DOLLAR);
}

static bool handle_client(FILE *client)
{
    int sock = fileno(client);
    char line[LINE_SIZE];
    if (!read_line(client, line)) {
        return false;
    }

    long number = strtol(line, NULL, 10);
    if (line[0] == '\0' || line[strspn(line, "0123456789")] != '\0' ||
        number > INT_MAX) {
        dprintf(sock, "Invalid account number.\n");
        return false;
    }

    Account *account = select_account((int)number);
    if (account == NULL) {
        dprintf(sock, "Account limit reached.\n");
        return false;
    }
    if (dprintf(sock, "OK\n") < 0) {
        return false;
    }

    while (read_line(client, line)) {
        if (strcmp(line, "exit") == 0) {
            dprintf(sock, "Exiting.\n");
            return true;
        }

        int sent;
        if (strcmp(line, "balance") == 0) {
            sent = dprintf(sock, "Current balance: $%lld.%02lld\n",
                           account->balance_cents / CENTS_PER_DOLLAR,
                           account->balance_cents % CENTS_PER_DOLLAR);
        } else {
            sent = process_transaction(sock, account, line);
        }
        if (sent < 0) {
            break;
        }
    }

    return false;
}

static int start_server(void)
{
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("socket");
        return -1;
    }

    int reuse_address = 1;
    if (setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &reuse_address,
                   sizeof(reuse_address)) < 0) {
        perror("setsockopt");
        close(sock);
        return -1;
    }

    struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_port = htons(SERVER_PORT),
        .sin_addr.s_addr = htonl(INADDR_ANY)
    };
    if (bind(sock, (struct sockaddr *)&address, sizeof(address)) < 0 ||
        listen(sock, 5) < 0) {
        perror("bind/listen");
        close(sock);
        return -1;
    }

    printf("Server listening on port %d\n", SERVER_PORT);
    fflush(stdout);
    return sock;
}

int main(void)
{
    signal(SIGPIPE, SIG_IGN);
    int listener = start_server();
    if (listener < 0) {
        return EXIT_FAILURE;
    }

    int status = EXIT_SUCCESS;
    for (;;) {
        int sock = accept(listener, NULL, NULL);
        if (sock < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("accept");
            status = EXIT_FAILURE;
            break;
        }

        FILE *client = fdopen(sock, "r");
        if (client == NULL) {
            perror("fdopen");
            close(sock);
            continue;
        }

        bool shutdown_requested = handle_client(client);
        fclose(client);
        if (shutdown_requested) {
            break;
        }
    }

    close(listener);
    return status;
}
