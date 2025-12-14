#ifndef BOARD_H
#define BOARD_H

typedef struct {
    char cells[3][3];
    char last_move;
} Board;

void board_init(Board *b);

int board_make_move(Board *b, int row, int col, char player);

char board_check_winner(const Board *b);

int board_is_full(const Board *b);

void board_print(const Board *b);

#endif
