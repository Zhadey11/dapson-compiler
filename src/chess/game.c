#include "blender.h"
#include "chess.h"

#include <stdio.h>

/* Una jugada completa: se valida, se anota en Blender y se muestra en pantalla */

int chess_play(ChessBoard *board, int piece, int to, int promotion, char *message,
               size_t size) {
  int from = board->square_of[piece];
  ChessMove move;

  if (!chess_move(board, piece, to, promotion, &move, message, size)) {
    return 0;
  }

  /* Blender: la jugada, la torre del enroque, la coronacion y el jaque */
  blender_record_move(piece, from, to, move.captured);
  if (move.rook >= 0) {
    blender_record_move(move.rook, move.rook_from, move.rook_to, -1);
  }
  if (move.promoted >= 0) {
    blender_record_promotion(piece, to, move.promoted);
  }
  int king = board->white_to_move ? 15 : 31;
  blender_record_check(board->in_check ? board->square_of[king] : -1);

  /* pantalla */
  char from_name[3];
  char to_name[3];
  chess_square_name(from, from_name);
  chess_square_name(to, to_name);
  printf("%s: %s -> %s", chess_piece_name(piece), from_name, to_name);
  if (move.captured >= 0) {
    printf(" (captura a %s)", chess_piece_name(move.captured));
  }
  if (move.rook >= 0) {
    printf(" (enroque)");
  }
  if (move.promoted >= 0) {
    printf(" (corona a %s)", chess_kind_name(move.promoted));
  }
  printf("\n");

  if (board->status == GAME_MATE) {
    printf("Jaque mate. Ganan las %s.\n", board->white_to_move ? "negras" : "blancas");
  } else if (board->status != GAME_ON) {
    printf("Fin de la partida: %s.\n", chess_status_text(board));
  } else if (board->in_check) {
    printf("Jaque a las %s.\n", board->white_to_move ? "blancas" : "negras");
  }
  return 1;
}