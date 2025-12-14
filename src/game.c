#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include <ctype.h>
#include <time.h>

#include "board.h"
#include "xmpp_client.h"

typedef enum {
    PHASE_IDLE = 0,
    PHASE_WAITING_ACCEPT,
    PHASE_IN_GAME
} GamePhase;

typedef struct {
    Board board;

    char my_symbol;
    char opp_symbol;
    char current_turn;

    GamePhase phase;

    char game_id[64];

    int  has_offer;
    char offer_from[128];
    char offer_symbol;

    XmppClient *xmpp;

    pthread_mutex_t lock;
} GameState;

static void trim_newline(char *s) {
    if (!s) return;
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r')) {
        s[--len] = '\0';
    }
}

static void generate_game_id(char *buf, size_t sz) {
    snprintf(buf, sz, "%s", "game-");
    size_t off = strlen(buf);
    snprintf(buf + off, sz - off, "%ld-%d", time(NULL), rand() % 10000);
}

static void print_help() {
    printf("\nCommands:\n");
    printf("  start        - start a new game (send invite)\n");
    printf("  accept       - accept incoming invite\n");
    printf("  play r c     - play at row r, col c (1..3)\n");
    printf("  exit curr    - exit current game\n");
    printf("  exit         - quit program\n");
    printf("  help         - show this help\n\n");
}

static void *xmpp_thread_func(void *arg) {
    xmpp_client_run((XmppClient *)arg);
    return NULL;
}

static void on_game_message(const char *from,
                            const char *action,
                            const char *game_id,
                            const char *status,
                            const char *symbol,
                            int has_move,
                            int row, int col,
                            void *userdata) {
    GameState *st = (GameState *)userdata;

    pthread_mutex_lock(&st->lock);

    if (strcmp(action, "start") == 0) {

        if (st->phase == PHASE_WAITING_ACCEPT &&
            strcmp(st->game_id, game_id) == 0 &&
            status && strcmp(status, "ok") == 0) {

            st->phase = PHASE_IN_GAME;
            board_init(&st->board);
            st->current_turn = 'X';

            printf("\nOpponent accepted your invitation!\n");
            printf("Game started. You are %c, opponent is %c.\n",
                   st->my_symbol, st->opp_symbol);
            printf("Initial board:\n");
            board_print(&st->board);

            if (st->current_turn == st->my_symbol) printf("Your turn.\n");
            else printf("Opponent's turn.\n");

            pthread_mutex_unlock(&st->lock);
            return;
        }

        if (st->phase != PHASE_IDLE) {
            pthread_mutex_unlock(&st->lock);
            return;
        }
        if (!status || strcmp(status, "offer") != 0) {
            pthread_mutex_unlock(&st->lock);
            return;
        }

        st->has_offer = 1;
        strncpy(st->offer_from, from, sizeof(st->offer_from) - 1);
        strncpy(st->game_id, game_id, sizeof(st->game_id) - 1);

        st->offer_symbol = symbol ? symbol[0] : 'X';

        printf("\n========================================\n");
        printf(" GAME INVITATION RECEIVED\n");
        printf(" From: %s\n", from);
        printf(" Opponent plays: %c\n", st->offer_symbol);
        printf(" Type 'accept' to start the game\n");
        printf("========================================\n\n");

        pthread_mutex_unlock(&st->lock);
        return;
    }

    if (strcmp(action, "ack") == 0) {
        pthread_mutex_unlock(&st->lock);
        return;
    }

    if (strcmp(action, "move") == 0 && has_move) {
        if (st->phase != PHASE_IN_GAME ||
            strcmp(st->game_id, game_id) != 0) {
            pthread_mutex_unlock(&st->lock);
            return;
        }

        if (!board_make_move(&st->board, row, col, st->opp_symbol)) {
            xmpp_send_game(st->xmpp, st->xmpp->opponent_jid,
                           "ack", st->game_id, "invalid",
                           NULL, 0, 0, 0, NULL);
            pthread_mutex_unlock(&st->lock);
            return;
        }

        char ms[2] = { st->opp_symbol, 0 };
        xmpp_send_game(st->xmpp, st->xmpp->opponent_jid,
                       "ack", st->game_id, "ok",
                       NULL, 1, row, col, ms);

        printf("\nOpponent moved to (%d, %d)\n", row + 1, col + 1);
        board_print(&st->board);

        char w = board_check_winner(&st->board);
        if (w == st->opp_symbol) {
            printf("Opponent (%c) wins!\n", st->opp_symbol);
            st->phase = PHASE_IDLE;
        } else if (w == 'D') {
            printf("Game is a draw.\n");
            st->phase = PHASE_IDLE;
        } else {
            st->current_turn = st->my_symbol;
            printf("Your turn.\n");
        }

        pthread_mutex_unlock(&st->lock);
        return;
    }

    if (strcmp(action, "exit") == 0) {
        printf("\nOpponent exited the game.\n");
        st->phase = PHASE_IDLE;
        st->has_offer = 0;
        board_init(&st->board);
        pthread_mutex_unlock(&st->lock);
        return;
    }

    pthread_mutex_unlock(&st->lock);
}

int main(void) {
    srand((unsigned)time(NULL));

    char jid[128], pass[128];

    printf("=== XMPP TicTacToe ===\n");
    printf("Enter your XMPP JID: ");
    fgets(jid, sizeof(jid), stdin);
    trim_newline(jid);

    printf("Enter your XMPP password: ");
    fgets(pass, sizeof(pass), stdin);
    trim_newline(pass);

    GameState st;
    memset(&st, 0, sizeof(st));
    st.phase = PHASE_IDLE;
    pthread_mutex_init(&st.lock, NULL);

    XmppClient client;
    st.xmpp = &client;

    printf("\nConnecting, please wait...\n");
    fflush(stdout);

    if (!xmpp_client_init(&client, jid, pass, "",
                          on_game_message, &st)) {
        fprintf(stderr, "Failed to connect to XMPP.\n");
        return 1;
    }

    pthread_t xmpp_thread;
    pthread_create(&xmpp_thread, NULL, xmpp_thread_func, &client);

    printf("\nLogged in as %s\n", jid);
    print_help();

    char line[256];
    while (1) {
        printf("> ");
        fflush(stdout);
        if (!fgets(line, sizeof(line), stdin)) break;
        trim_newline(line);

        /* ---------- START ---------- */
        if (strcmp(line, "start") == 0) {
            char opp[128], symbuf[8];
            printf("Opponent JID: ");
            fgets(opp, sizeof(opp), stdin);
            trim_newline(opp);

            printf("Your symbol (X/O): ");
            fgets(symbuf, sizeof(symbuf), stdin);
            char sym = toupper(symbuf[0]);
            if (sym != 'X' && sym != 'O') {
                printf("Invalid symbol.\n");
                continue;
            }

            pthread_mutex_lock(&st.lock);
            if (st.phase != PHASE_IDLE) {
                printf("Already in a game.\n");
                pthread_mutex_unlock(&st.lock);
                continue;
            }

            generate_game_id(st.game_id, sizeof(st.game_id));
            st.my_symbol = sym;
            st.opp_symbol = (sym == 'X') ? 'O' : 'X';
            st.phase = PHASE_WAITING_ACCEPT;

            strncpy(client.opponent_jid, opp,
                    sizeof(client.opponent_jid) - 1);
            pthread_mutex_unlock(&st.lock);

            char symstr[2] = { sym, 0 };
            xmpp_send_game(&client, opp, "start",
                           st.game_id, "offer",
                           symstr,
                           1, 0, 0,
                           symstr);

            printf("Invitation sent. Waiting for accept...\n");
            continue;
        }

        if (strcmp(line, "accept") == 0) {
            pthread_mutex_lock(&st.lock);
            if (!st.has_offer) {
                printf("No invitation to accept.\n");
                pthread_mutex_unlock(&st.lock);
                continue;
            }

            st.my_symbol = (st.offer_symbol == 'X') ? 'O' : 'X';
            st.opp_symbol = st.offer_symbol;
            st.phase = PHASE_IN_GAME;
            st.current_turn = 'X';

            strncpy(client.opponent_jid, st.offer_from,
                    sizeof(client.opponent_jid) - 1);
            st.has_offer = 0;

            board_init(&st.board);
            pthread_mutex_unlock(&st.lock);

            xmpp_send_game(&client, client.opponent_jid,
                           "start", st.game_id, "ok",
                           NULL, 0, 0, 0, NULL);

            printf("Game started! You are %c. Opponent is %c.\n", st.my_symbol, st.opp_symbol);
            printf("Initial board:\n");
            board_print(&st.board);

            if (st.current_turn == st.my_symbol) printf("Your turn.\n");
            else printf("Opponent's turn.\n");

            continue;
        }

        if (strncmp(line, "play ", 5) == 0) {
            int r, c;
            if (sscanf(line + 5, "%d %d", &r, &c) != 2) {
                printf("Usage: play r c\n");
                continue;
            }

            r--; c--;

            pthread_mutex_lock(&st.lock);
            if (st.phase != PHASE_IN_GAME) {
                printf("Not in a game.\n");
                pthread_mutex_unlock(&st.lock);
                continue;
            }
            if (st.current_turn != st.my_symbol) {
                printf("Not your turn.\n");
                pthread_mutex_unlock(&st.lock);
                continue;
            }

            if (!board_make_move(&st.board, r, c, st.my_symbol)) {
                printf("Invalid move.\n");
                pthread_mutex_unlock(&st.lock);
                continue;
            }

            printf("\nYou moved to (%d, %d)\n", r + 1, c + 1);
            board_print(&st.board);

            char sym[2] = { st.my_symbol, 0 };
            xmpp_send_game(&client, client.opponent_jid,
                           "move", st.game_id, "ok",
                           NULL, 1, r, c, sym);

            char w = board_check_winner(&st.board);
            if (w == st.my_symbol) {
                printf("You win!\n");
                st.phase = PHASE_IDLE;
            } else if (w == 'D') {
                printf("Draw.\n");
                st.phase = PHASE_IDLE;
            } else {
                st.current_turn = st.opp_symbol;
                printf("Opponent's turn.\n");
            }

            pthread_mutex_unlock(&st.lock);
            continue;
        }

        if (strcmp(line, "exit curr") == 0) {
            pthread_mutex_lock(&st.lock);
            if (st.phase != PHASE_IDLE) {
                xmpp_send_game(&client, client.opponent_jid,
                               "exit", st.game_id, "terminated",
                               NULL, 0, 0, 0, NULL);
                st.phase = PHASE_IDLE;
                board_init(&st.board);
            }
            pthread_mutex_unlock(&st.lock);
            continue;
        }

        if (strcmp(line, "exit") == 0) {
            break;
        }

        if (strcmp(line, "help") == 0) {
            print_help();
            continue;
        }

        printf("Unknown command. Type 'help'.\n");
    }

    xmpp_client_stop(&client);
    pthread_join(xmpp_thread, NULL);
    xmpp_client_cleanup(&client);
    pthread_mutex_destroy(&st.lock);

    printf("Goodbye.\n");
    return 0;
}