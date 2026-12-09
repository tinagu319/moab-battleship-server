#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "game.h"

static void test_would_block(void) {
    int pair[2];
    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, pair) == 0);
    int size = 1024;
    assert(setsockopt(pair[0], SOL_SOCKET, SO_SNDBUF, &size, sizeof(size)) == 0);
    char data[1024] = {0};
    while (send(pair[0], data, sizeof(data), MSG_DONTWAIT | MSG_NOSIGNAL) > 0) {}
    assert(errno == EAGAIN || errno == EWOULDBLOCK);

    Board *board = initialize_board();
    Player *clients[MAX_CLIENTS] = {NULL};
    clients[0] = create_player(pair[0], 0);
    assert(register_player(board, clients, clients[0], "Blocked", 5, 5, 0) == 0);
    assert(send_join_message(board, clients, clients[0]) == -1);
    // Failure is deferred, so callers' player and board pointers stay valid.
    assert(clients[0] != NULL && clients[0]->disconnected);
    remove_disconnected_players(board, clients);
    assert(clients[0] == NULL);
    for (int x = 0; x < 10; x++) {
        for (int y = 0; y < 10; y++) assert(board->cells[x][y] == NULL);
    }
    clear_board(board);
    close(pair[1]);
}

static void test_broadcast_failure_cascade(void) {
    Board *board = initialize_board();
    Player *clients[MAX_CLIENTS] = {NULL};
    int pairs[3][2];
    char *names[] = {"First", "Second", "Observer"};
    for (int i = 0; i < 3; i++) {
        assert(socketpair(AF_UNIX, SOCK_STREAM, 0, pairs[i]) == 0);
        clients[i] = create_player(pairs[i][0], i);
        assert(register_player(board, clients, clients[i], names[i], 5, 5, 0) == 0);
    }
    close(pairs[0][1]);
    close(pairs[1][1]);
    assert(send_miss_message(board, clients, clients[2], 0, 0) == -1);
    remove_disconnected_players(board, clients);
    assert(clients[0] == NULL && clients[1] == NULL && clients[2] != NULL);
    char buffer[256] = {0};
    size_t used = 0;
    const char *expected = "MISS Observer 0 0\nGG First\nGG Second\n";
    while (used < strlen(expected)) {
        ssize_t n = read(pairs[2][1], buffer + used, sizeof(buffer) - used - 1);
        assert(n > 0);
        used += (size_t)n;
    }
    assert(strcmp(buffer, expected) == 0);
    leave_game(board, clients, clients[2]);
    close(pairs[2][1]);
    clear_board(board);
}

int main(void) {
    test_would_block();
    test_broadcast_failure_cascade();
    puts("Socket send failure and would-block tests passed");
    return 0;
}
