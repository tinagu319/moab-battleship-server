#ifndef GAME_H
#define GAME_H
#include "board.h"
#include "player.h"
#include "message.h"
#include <stdio.h>
#include <stdlib.h>
// register the player with the given name, coordinates the player will occupy 5 cells in a straight line,
// location 0 ('|') varies y; location 1 ('-') varies x, as in the assignment.
// return 0 if the registration is successful, -1 if the name is invalid or the coordinates are invalid.
int register_player(Board *board,Player **clients, Player *player, char *name, int x, int y, int location  );
// bomb the ships at the given coordinates (x, y) on the board, if the victim dies, clear the player data,
// and send the appropriate message to the attacker and the victim
// Return 1 for a hit, 0 for a miss (including coordinates outside the board).
//clean all the ships in the cell.
int bomb_ships(Board *board, Player **clients, Player *attacker, int x, int y);

// process the messsage, if the player is registered, read the message as a bombing message,
// otherwise read the message as a registration message, get the name, coordinates, and location from the message,
// and call the appropriate function to register or bomb the player.
int process_client(Board *board, Player **clients, int index);

// remove the player from the board and clear the player data.
void leave_game(Board *board, Player **clients, Player *player);

// Reap failed clients after an operation; broadcasts may flag further failures.
void remove_disconnected_players(Board *board, Player **clients);

#endif
