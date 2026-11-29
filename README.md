*This project has been created as part of the 42 curriculum by aborda, makui.*

# ft_irc

## Description

`ft_irc` is an IRC server written in C++98. Several clients can connect at the same time, authenticate, join channels and exchange messages.

The server uses non-blocking sockets and a single `poll()` loop to handle new connections, incoming data and outgoing data. It does not use threads or forking, and server-to-server communication is not supported.

Supported commands:

| Category | Commands |
|---|---|
| Connection |  `PASS`, `NICK`, `USER`, `PING`, `QUIT` |
| Channels and messages | `JOIN`, `PART`, `PRIVMSG` |
| Channel operators | `KICK`, `INVITE`, `TOPIC`, `MODE` |

Channel modes: `i` (invite-only), `t` (topic restricted to operators), `k` (channel key), `o` (operator privilege), `l` (user limit).

## Instructions

### Compilation

```bash
make
```

The other rules are `clean`, `fclean` and `re`.

### Execution

```bash
./ircserv <port> <password>
```

Example: `./ircserv 6667 secret`. Press `Ctrl+C` to stop the server.

### Connecting

The reference client is **irssi**:

```
/connect 127.0.0.1 6667 secret
```

The server can also be tested with `nc`:

```bash
nc -C 127.0.0.1 6667
```

```
PASS secret
NICK alice
USER alice 0 * :Alice
JOIN #test
PRIVMSG #test :Hello!
```

## Resources

- [RFC 1459 - Internet Relay Chat Protocol](https://www.rfc-editor.org/rfc/rfc1459)
- [RFC 2812 - IRC Client Protocol](https://www.rfc-editor.org/rfc/rfc2812)
- [Modern IRC Client Protocol](https://modern.ircdocs.horse/)
- [Beej's Guide to Network Programming](https://beej.us/guide/bgnet/)
- Linux manual pages: `socket`, `bind`, `listen`, `accept`, `poll`, `recv`, `send`, `fcntl`, `setsockopt`, `signal`

### Use of AI

**Server and networking part (aborda), with Claude (Claude Code):**

- explanations of networking concepts (sockets, `poll()`, non-blocking I/O, signals) and of some C++ features (maps, iterators, exceptions);
- guidance on the server code (event loop, buffers, client removal, clean shutdown) and on `QUIT` and `PART`, through hints, code outlines to complete and code snippets;
- code reviews, and tests run with `nc` and Valgrind;
- suggestions for code comments, commit messages and Git workflow;
- drafting of study notes and of this README.

**Commands and channels part (makui), with Gemini:**

- AI-assisted exploration of IRC protocol rules and command behavior (using AI explanations to understand RFC specifications, command edge cases, and expected server responses before implementing them);
- Testing and debugging with nc and IRC clients (running manual command tests, verifying multi-client interactions, and fixing protocol or parsing bugs using AI-guided test scenarios);
