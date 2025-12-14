#ifndef XMPP_CLIENT_H
#define XMPP_CLIENT_H

#include <strophe.h>

typedef void (*game_callback)(const char *from,
                              const char *action,
                              const char *game_id,
                              const char *status,
                              const char *symbol,
                              int has_move,
                              int row, int col,
                              void *userdata);

typedef struct {
    char jid[128];
    char pass[128];
    char opponent_jid[128];

    xmpp_ctx_t *ctx;
    xmpp_conn_t *conn;

    game_callback on_game;
    void *cb_userdata;
} XmppClient;

int xmpp_client_init(XmppClient *client,
                     const char *jid,
                     const char *pass,
                     const char *opponent_jid,
                     game_callback cb,
                     void *userdata);

void xmpp_client_run(XmppClient *client);
void xmpp_client_stop(XmppClient *client);
void xmpp_client_cleanup(XmppClient *client);

void xmpp_send_game(XmppClient *client,
                    const char *to_jid,
                    const char *action,
                    const char *game_id,
                    const char *status,
                    const char *symbol,
                    int has_move,
                    int row, int col,
                    const char *move_symbol);

#endif
