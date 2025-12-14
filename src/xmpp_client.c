#include "xmpp_client.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#define GAME_ELEM "game"
#define GAME_NS   "urn:xmpp:tic-tac-toe:0"

static xmpp_stanza_t *child_by_name_and_ns(xmpp_stanza_t *parent,
                                           const char *name,
                                           const char *ns) {
    for (xmpp_stanza_t *c = xmpp_stanza_get_children(parent);
         c != NULL;
         c = xmpp_stanza_get_next(c)) {
        const char *n = xmpp_stanza_get_name(c);
        const char *cns = xmpp_stanza_get_ns(c);
        if (n && cns && strcmp(n, name) == 0 && strcmp(cns, ns) == 0) {
            return c;
        }
    }
    return NULL;
}

static int message_handler(xmpp_conn_t * const conn,
                           xmpp_stanza_t * const stanza,
                           void * const userdata) {
    XmppClient *client = (XmppClient *)userdata;

    const char *from = xmpp_stanza_get_attribute(stanza, "from");
    const char *name = xmpp_stanza_get_name(stanza);
    if (!from || !name || strcmp(name, "message") != 0) return 1;

    xmpp_stanza_t *game = child_by_name_and_ns(stanza, GAME_ELEM, GAME_NS);
    if (!game) return 1;

    const char *action  = xmpp_stanza_get_attribute(game, "action");
    const char *game_id = xmpp_stanza_get_attribute(game, "game-id");
    const char *status  = xmpp_stanza_get_attribute(game, "status");
    const char *symbol  = xmpp_stanza_get_attribute(game, "symbol");

    int has_move = 0;
    int row = -1, col = -1;
    const char *move_symbol = NULL;

    xmpp_stanza_t *mv = xmpp_stanza_get_child_by_name(game, "move");
    if (mv) {
        const char *rs = xmpp_stanza_get_attribute(mv, "row");
        const char *cs = xmpp_stanza_get_attribute(mv, "col");
        const char *ss = xmpp_stanza_get_attribute(mv, "symbol");
        if (rs && cs) {
            row = atoi(rs);
            col = atoi(cs);
            has_move = 1;
        }
        move_symbol = ss;
        if (has_move && move_symbol) symbol = move_symbol;
    }

    if (client->on_game) {
        client->on_game(from, action ? action : "",
                        game_id ? game_id : "",
                        status ? status : "",
                        symbol, has_move, row, col,
                        client->cb_userdata);
    }

    return 1;
}

static void conn_handler(xmpp_conn_t * const conn,
                         const xmpp_conn_event_t status,
                         const int error,
                         xmpp_stream_error_t * const stream_error,
                         void * const userdata) {
    XmppClient *client = (XmppClient *)userdata;

    if (status == XMPP_CONN_CONNECT) {
        printf("Connected to XMPP server.\n");

        xmpp_stanza_t *pres = xmpp_stanza_new(client->ctx);
        xmpp_stanza_set_name(pres, "presence");
        xmpp_send(conn, pres);
        xmpp_stanza_release(pres);

        xmpp_handler_add(conn, message_handler, NULL, "message", NULL, userdata);
    } else {
        printf("Disconnected from XMPP server.\n");
        xmpp_stop(client->ctx);
    }
}

int xmpp_client_init(XmppClient *client,
                     const char *jid,
                     const char *pass,
                     const char *opponent_jid,
                     game_callback cb,
                     void *userdata) {
    memset(client, 0, sizeof(*client));
    strncpy(client->jid, jid, sizeof(client->jid) - 1);
    strncpy(client->pass, pass, sizeof(client->pass) - 1);
    if (opponent_jid)
        strncpy(client->opponent_jid, opponent_jid, sizeof(client->opponent_jid) - 1);

    client->on_game = cb;
    client->cb_userdata = userdata;

    xmpp_initialize();
    xmpp_log_t *log = xmpp_get_default_logger(XMPP_LEVEL_INFO);
    client->ctx = xmpp_ctx_new(NULL, log);
    if (!client->ctx) return 0;

    client->conn = xmpp_conn_new(client->ctx);
    if (!client->conn) return 0;

    xmpp_conn_set_jid(client->conn, client->jid);
    xmpp_conn_set_pass(client->conn, client->pass);

    int res = xmpp_connect_client(client->conn, NULL, 0, conn_handler, client);
    if (res != XMPP_EOK) return 0;

    return 1;
}

void xmpp_client_run(XmppClient *client) {
    if (!client->ctx) return;
    xmpp_run(client->ctx);
}

void xmpp_client_stop(XmppClient *client) {
    if (client->conn) xmpp_disconnect(client->conn);
}

void xmpp_client_cleanup(XmppClient *client) {
    if (client->conn) {
        xmpp_conn_release(client->conn);
        client->conn = NULL;
    }
    if (client->ctx) {
        xmpp_ctx_free(client->ctx);
        client->ctx = NULL;
    }
    xmpp_shutdown();
}

void xmpp_send_game(XmppClient *client,
                    const char *to_jid,
                    const char *action,
                    const char *game_id,
                    const char *status,
                    const char *symbol,
                    int has_move,
                    int row, int col,
                    const char *move_symbol) {
    if (!client->ctx || !client->conn) return;

    if (!game_id || game_id[0] == '\0') return;

    xmpp_stanza_t *message = xmpp_stanza_new(client->ctx);
    xmpp_stanza_set_name(message, "message");
    xmpp_stanza_set_type(message, "chat");
    xmpp_stanza_set_attribute(message, "to", to_jid);

    if (game_id && game_id[0] != '\0') {
        xmpp_stanza_t *thread = xmpp_stanza_new(client->ctx);
        xmpp_stanza_set_name(thread, "thread");
        xmpp_stanza_set_text(thread, game_id);
        xmpp_stanza_add_child(message, thread);
        xmpp_stanza_release(thread);
    }

    const char *body_text = NULL;
    if (action) {
        if (strcmp(action, "move") == 0) body_text = "move";
        else if (strcmp(action, "ack") == 0) body_text = "move";
        else if (strcmp(action, "start") == 0) body_text = "start";
        else if (strcmp(action, "exit") == 0) body_text = "exit";
    }
    if (body_text) {
        xmpp_stanza_t *body = xmpp_stanza_new(client->ctx);
        xmpp_stanza_set_name(body, "body");
        xmpp_stanza_set_text(body, body_text);
        xmpp_stanza_add_child(message, body);
        xmpp_stanza_release(body);
    }

    xmpp_stanza_t *game = xmpp_stanza_new(client->ctx);
    xmpp_stanza_set_name(game, GAME_ELEM);
    xmpp_stanza_set_ns(game, GAME_NS);

    if (action)  xmpp_stanza_set_attribute(game, "action", action);
    if (game_id) xmpp_stanza_set_attribute(game, "game-id", game_id);
    if (status)  xmpp_stanza_set_attribute(game, "status", status);

    if (symbol) xmpp_stanza_set_attribute(game, "symbol", symbol);

    if (has_move) {
        char rs[16], cs[16];
        snprintf(rs, sizeof(rs), "%d", row);
        snprintf(cs, sizeof(cs), "%d", col);

        xmpp_stanza_t *mv = xmpp_stanza_new(client->ctx);
        xmpp_stanza_set_name(mv, "move");
        xmpp_stanza_set_attribute(mv, "row", rs);
        xmpp_stanza_set_attribute(mv, "col", cs);
        if (move_symbol) xmpp_stanza_set_attribute(mv, "symbol", move_symbol);

        xmpp_stanza_add_child(game, mv);
        xmpp_stanza_release(mv);
    }

    xmpp_stanza_add_child(message, game);
    xmpp_stanza_release(game);

    xmpp_send(client->conn, message);
    xmpp_stanza_release(message);
}