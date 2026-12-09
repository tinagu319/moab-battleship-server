#ifndef MESSAGE_H
#define MESSAGE_H
#include "board.h"
#include "player.h"
// send the join message to all registered players, including the new player
int send_join_message(Board *board, Player **clients, Player *new_player);

// broadcast the hit message to all registered players
int send_hit_message(Board *board, Player **clients, Player *attacker, Player *victim, int x, int y);

// broadcast the miss message to all registered players
int send_miss_message(Board *board, Player **clients, Player *attacker, int x, int y);

// send the death message to all the players
int send_GG_message(Board *board, Player **clients, Player *victim);

// send the invalid message to the player
int send_invalid_message(Board *board, Player **clients, int index);

// send the taken message to the player
int send_taken_message(Board *board, Player **clients, int index);

// send the welcome message to the player
int send_welcome_message(Board *board, Player **clients, int index);



#endif
