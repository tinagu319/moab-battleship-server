#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "game.h"

static int if_cell_valid(int x, int y) {
    return x >= 0 && x < 10 && y >= 0 && y < 10;
}

int register_player(Board *board, Player **clients, Player *player,
                    char *name, int x, int y, int location) {
    if (player == NULL) return -1;
    int cell[5][2];
    if (!is_name_valid(NULL, name) || !if_cell_valid(x, y) ||
        (location != 0 && location != 1)) goto invalid;
    for (int i = -2; i <= 2; i++) {
        cell[i + 2][0] = x + (location == 1 ? i : 0);
        cell[i + 2][1] = y + (location == 0 ? i : 0);
        if (!if_cell_valid(cell[i + 2][0], cell[i + 2][1])) goto invalid;
    }
    // Syntax and placement errors take precedence over duplicate names.
    if (!is_name_valid(clients, name)) {
        return send_taken_message(board, clients, player->index) < 0 ? -2 : -3;
    }
    if (add_player(board, player, cell) < 0) goto invalid;
    strcpy(player->name, name);
    player->registered = 1;
    return 0;

invalid:
    return send_invalid_message(board, clients, player->index) < 0 ? -2 : -1;
}

int bomb_ships(Board *board, Player **clients, Player *attacker, int x, int y) {
    if (!if_cell_valid(x, y) || board->cells[x][y] == NULL) {
        send_miss_message(board, clients, attacker, x, y);
        return 0;
    }
    Player_list *hits = board->cells[x][y];
    board->cells[x][y] = NULL;
    // Report every hit before freeing anyone: the attacker may also be a victim.
    for (Player_list *node = hits; node != NULL; node = node->next) {
        hit_ship(node->player);
        send_hit_message(board, clients, attacker, node->player, x, y);
    }
    while (hits != NULL) {
        Player_list *next = hits->next;
        if (!is_player_alive(hits->player)) {
            leave_game(board, clients, hits->player);
        }
        free(hits);
        hits = next;
    }
    return 1;
}

static int parse_number(const char *token, int *value) {
    char *end;
    errno = 0;
    long number = strtol(token, &end, 10);
    if (errno == ERANGE || end == token || *end != '\0' ||
        number < INT_MIN || number > INT_MAX) return -1;
    *value = (int)number;
    return 0;
}

static int process_message(Board *board, Player **clients, Player *player,
                           char *message, size_t length) {
    if (memchr(message, '\0', length) != NULL) goto invalid;
    char *tokens[6];
    int count = 0;
    char *token = strtok(message, " \t\r\v\f");
    while (token != NULL && count < 6) {
        tokens[count++] = token;
        token = strtok(NULL, " \t\r\v\f");
    }
    int x, y;
    if (player->registered) {
        if (count != 3 || strcmp(tokens[0], "BOMB") != 0 ||
            parse_number(tokens[1], &x) < 0 ||
            parse_number(tokens[2], &y) < 0) goto invalid;
        return bomb_ships(board, clients, player, x, y);
    }
    if (count != 5 || strcmp(tokens[0], "REG") != 0 ||
        parse_number(tokens[2], &x) < 0 || parse_number(tokens[3], &y) < 0 ||
        (strcmp(tokens[4], "|") != 0 && strcmp(tokens[4], "-") != 0)) {
        goto invalid;
    }
    if (register_player(board, clients, player, tokens[1], x, y,
                        tokens[4][0] == '|' ? 0 : 1) != 0) return -1;
    send_welcome_message(board, clients, player->index);
    send_join_message(board, clients, player);
    return 0;

invalid:
    send_invalid_message(board, clients, player->index);
    return -1;
}

int process_client(Board *board, Player **clients, int index) {
    Player *player = clients[index];
    if (player == NULL) return -1;
    char buffer[1024];
    ssize_t bytes_read = read(player->cfd, buffer, sizeof(buffer));
    if (bytes_read < 0 &&
        (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)) return 0;
    if (bytes_read <= 0) {
        leave_game(board, clients, player);
        remove_disconnected_players(board, clients);
        return -1;
    }
    for (ssize_t i = 0; i < bytes_read; i++) {
        if (buffer[i] == '\n') {
            size_t length = player->input_length;
            player->input[length] = '\0';
            player->input_length = 0;
            process_message(board, clients, player, player->input, length);
            remove_disconnected_players(board, clients);
            if (clients[index] == NULL) return -1;
        } else {
            if (player->input_length == MAX_MESSAGE_LENGTH) {
                leave_game(board, clients, player);
                remove_disconnected_players(board, clients);
                return -1;
            }
            player->input[player->input_length++] = buffer[i];
        }
    }
    return 0;
}

void leave_game(Board *board, Player **clients, Player *player) {
    if (player == NULL) return;
    if (player->registered) send_GG_message(board, clients, player);
    clients[player->index] = NULL;
    close(player->cfd);
    for (int x = 0; x < 10; x++) {
        for (int y = 0; y < 10; y++) {
            Player_list **link = &board->cells[x][y];
            while (*link != NULL) {
                if ((*link)->player == player) {
                    Player_list *node = *link;
                    *link = node->next;
                    free(node);
                } else {
                    link = &(*link)->next;
                }
            }
        }
    }
    clear_player(player);
}

void remove_disconnected_players(Board *board, Player **clients) {
    int removed;
    do {
        removed = 0;
        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (clients[i] != NULL && clients[i]->disconnected) {
                leave_game(board, clients, clients[i]);
                removed = 1;
            }
        }
    } while (removed);
}
