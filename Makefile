CFLAGS ?= -std=c11 -Wall -Wextra

.PHONY: all clean
all: Client Server

Client: Client.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $< $(LDLIBS)

Server: Server.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $< $(LDLIBS)

clean:
	$(RM) Client Server
