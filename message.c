#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>

#include "message.h"

// Sending never frees players or board nodes. Cleanup follows the operation,
// so a failed broadcast cannot invalidate its caller.
static int send_message(Player *player, const char *message) {
    if (player == NULL || player->disconnected) return -1;
    size_t length = strlen(message);
    size_t sent = 0;
    while (sent < length) {
        ssize_t n = send(player->cfd, message + sent, length - sent,
                         MSG_DONTWAIT | MSG_NOSIGNAL);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) {
            player->disconnected = 1;
            return -1;
        }
        sent += (size_t)n;
    }
    return 0;
}

static int broadcast(Player **clients, const char *message) {
    int result = 0;
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i] != NULL && clients[i]->registered &&
            send_message(clients[i], message) < 0) result = -1;
    }
    return result;
}

int send_join_message(Board *board, Player **clients, Player *new_player) {
    (void)board;
    char buffer[128];
    snprintf(buffer, sizeof(buffer), "JOIN %s\n", new_player->name);
    return broadcast(clients, buffer);
}

int send_hit_message(Board *board, Player **clients, Player *attacker,
                     Player *victim, int x, int y) {
    (void)board;
    char buffer[128];
    snprintf(buffer, sizeof(buffer), "HIT %s %d %d %s\n",
             attacker->name, x, y, victim->name);
    return broadcast(clients, buffer);
}

int send_miss_message(Board *board, Player **clients, Player *attacker,
                      int x, int y) {
    (void)board;
    char buffer[128];
    snprintf(buffer, sizeof(buffer), "MISS %s %d %d\n", attacker->name, x, y);
    return broadcast(clients, buffer);
}

int send_GG_message(Board *board, Player **clients, Player *victim) {
    (void)board;
    char buffer[128];
    snprintf(buffer, sizeof(buffer), "GG %s\n", victim->name);
    return broadcast(clients, buffer);
}

int send_invalid_message(Board *board, Player **clients, int index) {
    (void)board;
    return send_message(clients[index], "INVALID\n");
}

int send_taken_message(Board *board, Player **clients, int index) {
    (void)board;
    return send_message(clients[index], "TAKEN\n");
}

int send_welcome_message(Board *board, Player **clients, int index) {
    (void)board;
    return send_message(clients[index], "WELCOME\n");
}
