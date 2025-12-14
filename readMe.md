# XMPP Tic-Tac-Toe (C / Java Compatible)

## Overview

This project is a **terminal-based multiplayer Tic-Tac-Toe game written in C** that allows two players to play against each other **over the internet using XMPP (Jabber)**.

The game uses:
- **C + libstrophe** for XMPP networking
- **POSIX threads** for concurrency
- A **custom XMPP protocol extension** for game communication

The C client is **fully interoperable with a Java client built using the Smack library**, as long as both sides follow the same protocol.

---

## Features

- Online two-player Tic-Tac-Toe via XMPP
- Interactive terminal dashboard
- Incoming invitations can be accepted
- Board printed:
    - when the game starts
    - after every move
- Clear turn indication (“Your turn” / “Opponent’s turn”)
- User-friendly input (rows and columns entered as **1–3**)
- Java Smack compatibility
- Safe handling of XMPP `<thread>` to avoid disconnects

---

## How the Program Works

1. The user launches the program.
2. The user enters:
    - XMPP JID
    - XMPP password
3. The program connects to the XMPP server.
4. A command menu is displayed.
5. The user can:
    - send a game invitation
    - wait for incoming invitations
    - accept an invitation
    - play Tic-Tac-Toe moves
    - exit the current game or quit the program

The XMPP event loop runs in a **separate thread**, allowing real-time message handling while waiting for user input.

---

## Commands

| Command | Description |
|------|------------|
| `start` | Send a game invitation |
| `accept` | Accept an incoming invitation |
| `play r c` | Play a move (rows/cols are **1–3**) |
| `exit curr` | Exit the current game |
| `exit` | Quit the program |
| `help` | Show help |

---

## Test Accounts (For Quick Testing)

You can test the game immediately using these XMPP accounts.

**Users:**
- `vahe48@xmpp.jp`
- `vahe84@xmpp.jp`

**Password (for both):**
- `Usethistestaccountforgame.2025?`

Run the program in **two terminals** and log in using different users.

---

## XMPP Protocol

### Custom Game Extension

All game data is sent inside an XMPP `<message>` stanza using a custom extension:

- **Element:** `game`
- **Namespace:** `urn:xmpp:tic-tac-toe:0`

Every message **always includes a `<thread>` element** containing the `game-id`.  
This is **required** to prevent Smack from disconnecting due to empty threads.

---

## Supported Actions

### `start` — Game Invitation and Acceptance

This action is used for **both inviting and accepting** a game.

#### Invitation
- `action="start"`
- `status="offer"`
- Contains inviter’s symbol (`X` or `O`)

#### Acceptance
- `action="start"`
- `status="ok"`
- Confirms the start of the game

> **Important:**  
> Game acceptance is **not** done using `ack`.  
> It is done using `start + status="ok"` to match Java Smack behavior.

---

### `move` — Send a Move

Sent when a player makes a move.

- Contains a `<move>` child element with:
    - `row` (0–2)
    - `col` (0–2)
    - `symbol` (`X` or `O`)
- The opponent updates the board and sends back a move acknowledgment.

---

### `ack` — Move Acknowledgment

Used **only** to acknowledge moves.

- `status="ok"` → move accepted
- `status="invalid"` → move rejected

This action is **not used** for accepting game invitations.

---

### `exit` — Exit the Game

Sent when a player leaves the current game.

- Terminates the game for both players
- Resets local state

---

## File Structure

### `game.c`
- Main program logic
- User interface and command handling
- Game state management
- Turn control
- Java interoperability logic

### `xmpp_client.c`
- XMPP connection handling (libstrophe)
- Message parsing
- Custom game extension creation
- Safe `<thread>` and `<body>` handling

### `xmpp_client.h`
- XMPP client interface
- Callback definitions
- Shared data structures

### `board.c`
- Tic-Tac-Toe board logic
- Move validation
- Winner/draw detection
- Board rendering

### `board.h`
- Board data structure
- Function declarations

---

## Java Compatibility

This client is compatible with Java Smack clients provided that:

- `<thread>` is always present and non-empty
- Invitations use `start + status="offer"`
- Acceptance uses `start + status="ok"`
- Moves are acknowledged with `ack`
- Namespace matches exactly: `urn:xmpp:tic-tac-toe:0`

---

## Summary

This project demonstrates:
- real-time communication using XMPP
- cross-language interoperability (C ↔ Java)
- custom protocol design
- multithreaded terminal applications in C
