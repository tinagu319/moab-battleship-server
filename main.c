#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#include "game.h"

static int nonblocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    return flags < 0 ? -1 : fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s PORT\n", argv[0]);
        return EXIT_FAILURE;
    }
    char *end;
    errno = 0;
    long port = strtol(argv[1], &end, 10);
    if (errno != 0 || end == argv[1] || *end != '\0' || port < 1 || port > 65535) {
        fprintf(stderr, "Invalid port number\n");
        return EXIT_FAILURE;
    }
    signal(SIGPIPE, SIG_IGN);
    int sfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sfd < 0) {
        perror("socket");
        return EXIT_FAILURE;
    }
    if (sfd >= FD_SETSIZE || nonblocking(sfd) < 0) {
        fprintf(stderr, "Cannot monitor listening socket\n");
        close(sfd);
        return EXIT_FAILURE;
    }
    int reuse = 1;
    if (setsockopt(sfd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0) {
        perror("setsockopt");
        close(sfd);
        return EXIT_FAILURE;
    }
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((unsigned short)port);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(sfd, (struct sockaddr *)&addr, sizeof(addr)) < 0 ||
        listen(sfd, SOMAXCONN) < 0) {
        perror("bind/listen");
        close(sfd);
        return EXIT_FAILURE;
    }
    Board *board = initialize_board();
    if (board == NULL) {
        perror("calloc");
        close(sfd);
        return EXIT_FAILURE;
    }
    Player *clients[MAX_CLIENTS] = {NULL};
    for (;;) {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(sfd, &readfds);
        int max_fd = sfd;
        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (clients[i] != NULL) {
                FD_SET(clients[i]->cfd, &readfds);
                if (clients[i]->cfd > max_fd) max_fd = clients[i]->cfd;
            }
        }
        if (select(max_fd + 1, &readfds, NULL, NULL, NULL) < 0) {
            if (errno == EINTR) continue;
            perror("select");
            break;
        }
        // Handle existing clients before accepting, to avoid reusing a ready fd.
        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (clients[i] != NULL && FD_ISSET(clients[i]->cfd, &readfds)) {
                process_client(board, clients, i);
            }
        }
        if (FD_ISSET(sfd, &readfds)) {
            int cfd = accept(sfd, NULL, NULL);
            if (cfd < 0) {
                if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
                    perror("accept");
                }
                continue;
            }
            int slot = 0;
            while (slot < MAX_CLIENTS && clients[slot] != NULL) slot++;
            if (cfd >= FD_SETSIZE || slot == MAX_CLIENTS || nonblocking(cfd) < 0) {
                close(cfd);
                continue;
            }
            clients[slot] = create_player(cfd, slot);
            if (clients[slot] == NULL) close(cfd);
        }
    }
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i] != NULL) {
            close(clients[i]->cfd);
            clear_player(clients[i]);
        }
    }
    clear_board(board);
    close(sfd);
    return EXIT_FAILURE;
}
