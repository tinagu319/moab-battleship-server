#ifndef PLAYER_H
#define PLAYER_H
#include <stddef.h>

#define MAX_CLIENTS 1024
#define MAX_MESSAGE_LENGTH 100

typedef struct Player{
    int health;
    char name[21];
    int cfd; // client file descriptor
    int registered; // 1 if registered, 0 otherwise
    int index; // index in the clients array
    int disconnected; // send failure; remove after the current operation
    char input[MAX_MESSAGE_LENGTH + 1];
    size_t input_length;
} Player;



// create a new player with the given client file descriptor,set registered to 0, and set index in the clients array
Player *create_player(int cfd, int index);

// decrease the health of the player by 1
int hit_ship(Player *player);

// check if the player is alive (health > 0)
int is_player_alive(Player *player);

// clear the player data and free the memory
int clear_player(Player *player);

// Validate name syntax and, if clients is non-NULL, check for duplicates.
int is_name_valid(Player **clients, const char *name);
#endif
