#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "board.h"
#include "player.h"


Board *initialize_board() {
    return (Board *)calloc(1, sizeof(Board)); // allocate memory for the board and initialize to zero
}

int add_player(Board *board, Player *player, int cell[5][2]) { // add player to the board
    if (board == NULL || player == NULL) {
        return -1; // invalid input
    }
    Player_list *nodes[5] = {NULL};
    for (int i = 0; i < 5; i++) {
        if (cell[i][0] < 0 || cell[i][0] >= 10 ||
            cell[i][1] < 0 || cell[i][1] >= 10) return -1;
    }
    // Allocate everything first so a failed registration leaves no ship behind.
    for (int i = 0; i < 5; i++) {
        nodes[i] = malloc(sizeof(*nodes[i]));
        if (nodes[i] == NULL) {
            for (int j = 0; j < i; j++) free(nodes[j]);
            return -1;
        }
        nodes[i]->player = player;
    }
    for (int i = 0; i < 5; i++) {
        int x = cell[i][0];
        int y = cell[i][1];
        nodes[i]->next = board->cells[x][y];
        board->cells[x][y] = nodes[i];
    }


    return 0;
}// add player to the board

int clear_cell(Board *board, int x, int y) {
    if (board == NULL || x < 0 || x >= 10 || y < 0 || y >= 10) {
        return -1; // invalid input
    }
    Player_list *current = board->cells[x][y];
    while (current != NULL) {
        Player_list *temp = current;
        current = current->next;
        free(temp);
    }
    board->cells[x][y] = NULL; // set the cell to NULL after clearing
    return 0;
} // clear the cell at (x, y)
void clear_board(Board *board) {
    if (board == NULL) {
        return;
    }
    for (int i = 0; i < 10; i++) {
        for (int j = 0; j < 10; j++) {
            clear_cell(board, i, j);
        }
    }
    free(board);
} // clear the board and free the memory
