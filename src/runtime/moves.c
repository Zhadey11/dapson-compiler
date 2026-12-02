#include "chess.h"
#include "runtime_internal.h"

#include <stdio.h>

/* mover pieza hacia casilla [como reina];  el tablero es uno solo para todo el programa */

static ChessBoard board;
static int board_ready = 0;

int runtime_execute_move(const ASTNode *node) {
  if (!board_ready) {
    chess_board_init(&board);
    board_ready = 1;
  }

  char message[160];
  if (!chess_play(&board, node->data.move.piece, node->data.move.square,
                  node->data.move.promotion, message, sizeof(message))) {
    return runtime_error(node->line, "movimiento ilegal: %s", message);
  }
  return 1;
}