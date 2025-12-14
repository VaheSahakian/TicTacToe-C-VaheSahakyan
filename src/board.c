#include "board.h"
#include <stdio.h>

void board_init(Board *b) {
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            b->cells[i][j] = ' ';
        }
    }
    b->last_move = ' ';
}

int board_make_move(Board *b, int row, int col, char player) {
    if (row < 0 || row > 2 || col < 0 || col > 2) return 0;
    if (b->cells[row][col] != ' ') return 0;
    b->cells[row][col] = player;
    b->last_move = player;
    return 1;
}

static char check_line(char a, char b, char c) {
    if (a == ' ' || b == ' ' || c == ' ') return 'N';
    if (a == b && b == c) return a;
    return 'N';
}

char board_check_winner(const Board *b) {

    for (int i = 0; i < 3; ++i) {
        char w = check_line(b->cells[i][0], b->cells[i][1], b->cells[i][2]);
        if (w != 'N') return w;
    }

    for (int j = 0; j < 3; ++j) {
        char w = check_line(b->cells[0][j], b->cells[1][j], b->cells[2][j]);
        if (w != 'N') return w;
    }

    char w = check_line(b->cells[0][0], b->cells[1][1], b->cells[2][2]);
    if (w != 'N') return w;
    w = check_line(b->cells[0][2], b->cells[1][1], b->cells[2][0]);
    if (w != 'N') return w;

    if (board_is_full(b)) return 'D';
    return 'N';
}

int board_is_full(const Board *b) {
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            if (b->cells[i][j] == ' ') return 0;
        }
    }
    return 1;
}

void board_print(const Board *b) {
    printf("\n");
    for (int i = 0; i < 3; ++i) {
        printf(" %c | %c | %c \n",
               b->cells[i][0],
               b->cells[i][1],
               b->cells[i][2]);
        if (i < 2) {
            printf("---+---+---\n");
        }
    }
    printf("\n");
}
