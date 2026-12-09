
#ifndef BOARD_H
#define BOARD_H
#include "player.h"

typedef struct Player_list{
    Player *player;
    struct Player_list *next;
} Player_list;

typedef struct Board{
    Player_list *cells[10][10]; // 10x10 board of Player_list
} Board;


Board *initialize_board();
int add_player(Board *board, Player *player, int cell[5][2]); // add player to the particular cells on the board
int clear_cell(Board *board, int x, int y); // clear all the boats at (x, y)
void clear_board(Board *board);
#endif
