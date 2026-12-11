# Lab 14 Networking Banking Application

This lab demonstrates TCP sockets with a C client and server. The client sends banking commands, and the server maintains an in-memory balance for each account.

## Build

From the repository directory in Ubuntu or WSL, run `make`. This builds `Client` and `Server` using a C compiler.

## Run

1. In one terminal, run `./Server` from the repository directory.
2. In a second terminal, run `./Client` from the same directory. The client connects to `127.0.0.1` on TCP port `1234`.
3. Enter an account number, such as `123`. A new account starts with `$1,000.00`.
4. Enter commands one at a time.

   The server rejects the `$1,200.00` withdrawal, reports a final balance of `$1,098.90`, and shuts down along with the client on `exit`.

The server appends successful deposits and withdrawals to `transaction_log.txt` in the directory where you started the server. Account balances reset when the server restarts.

Run `make clean` to remove the two executables.
