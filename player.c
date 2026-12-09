#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "player.h"
Player *create_player(int cfd, int index) {
    Player *new_player = calloc(1, sizeof(Player));
    if (new_player == NULL) {
        perror("malloc failed");
        return NULL;
    }
    new_player->index = index;
    new_player->cfd = cfd;
    new_player->health = 5; // initialize health
    new_player->registered = 0;
    return new_player;
} // create a new player with the given client file descriptor

int hit_ship(Player *player) {
    if (player == NULL) {
        return -1;
    }
    player->health--;
    return 0;
} // decrease the health of the player by 1

int is_name_valid(Player **clients, const char *name) {
    if (name == NULL || name[0] == '\0' || strlen(name) > 20) {
        return 0; // invalid name
    }
    for (int i = 0; name[i] != '\0'; i++) {
        if (!((name[i] >= 'a' && name[i] <= 'z') || (name[i] >= 'A' && name[i] <= 'Z') || (name[i] >= '0' && name[i] <= '9') || name[i] == '-')) {
            return 0; // invalid character
        }
    }
    for (int i = 0; clients != NULL && i < MAX_CLIENTS; i++) {
        if (clients[i] != NULL && clients[i]->registered== 1 && strcmp(clients[i]->name, name) == 0) {
            return 0; // name already taken
        }
    }
    return 1; // valid name
} // check if the name is valid (only letters and numbers, length <= 20, no same name as existing players)


int is_player_alive(Player *player) {
    if (player == NULL) {
        return -1;
    }
    return player->health > 0;
} // check if the player is alive (health > 0)

int clear_player(Player *player) {
    if (player == NULL) {
        return -1;
    }
    free(player);
    return 0;
} // clear the player data and free the memory
