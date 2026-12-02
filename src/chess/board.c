#include "chess.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* El tablero y las reglas del ajedrez */

/* Casilla inicial de las 16 piezas blancas; las negras son la misma
   casilla reflejada (sq ^ 56 cambia la fila 1 por la 8, la 2 por la 7...) */
static const int white_start[16] = {8, 9, 10, 11, 12, 13, 14, 15, /* peones   */
                                    0, 7,                         /* torres   */
                                    1, 6,                         /* caballos */
                                    2, 5,                         /* alfiles  */
                                    3,                            /* reina    */
                                    4};                           /* rey      */

static int sign(int value) { return (value > 0) - (value < 0); }

static int king_of(int white) { return white ? 15 : 31; }

/* ---------- posicion y repeticiones ---------- */

/* Los derechos de enroque (4 bits): rey y torre sin moverse */
static int castle_rights(const ChessBoard *board) {
  int bits = 0;
  for (int white = 0; white <= 1; white++) {
    int king = king_of(white);
    int home = white ? 4 : 60;
    if (board->moved[king] || board->square_of[king] != home) {
      continue;
    }
    for (int side = 0; side <= 1; side++) { /* 0 = lado de dama, 1 = de rey */
      int corner = side ? home + 3 : home - 4;
      int rook = board->piece_at[corner];
      if (rook >= 0 && (rook < 16) == white && board->kind_of[rook] == KIND_TORRE &&
          !board->moved[rook]) {
        bits |= 1 << (white * 2 + side);
      }
    }
  }
  return bits;
}

/* Un numero para cada posicion; dos posiciones iguales dan el mismo numero */
static unsigned long long position_key(const ChessBoard *board) {
  unsigned long long key = 1469598103934665603ULL; /* FNV-1a */
  for (int square = 0; square < CHESS_SQUARES; square++) {
    int piece = board->piece_at[square];
    int code = piece < 0 ? 0 : 1 + board->kind_of[piece] + (piece < 16 ? 0 : 6);
    key = (key ^ (unsigned long long)code) * 1099511628211ULL;
  }
  key = (key ^ (unsigned long long)board->white_to_move) * 1099511628211ULL;
  key = (key ^ (unsigned long long)castle_rights(board)) * 1099511628211ULL;
  key = (key ^ (unsigned long long)(board->en_passant + 1)) * 1099511628211ULL;
  return key;
}

void chess_board_init(ChessBoard *board) {
  for (int square = 0; square < CHESS_SQUARES; square++) {
    board->piece_at[square] = -1;
  }
  for (int piece = 0; piece < CHESS_PIECES; piece++) {
    int square = white_start[piece % 16];
    if (piece >= 16) {
      square ^= 56;
    }
    board->square_of[piece] = square;
    board->piece_at[square] = piece;
    board->kind_of[piece] = chess_piece_kind(piece);
    board->moved[piece] = 0;
  }
  board->white_to_move = 1;
  board->en_passant = -1;
  board->halfmove = 0;
  board->in_check = 0;
  board->status = GAME_ON;
  board->history_count = 0;
  board->history[board->history_count++] = position_key(board);
}

/* Copia la posicion (sin la lista de repeticiones, que es muy grande) */
static void copy_position(ChessBoard *to, const ChessBoard *from) {
  memcpy(to, from, offsetof(ChessBoard, history));
}

/* ---------- ataques ---------- */

/* En linea recta o diagonal: hay alguna pieza entre "from" y "to"?
   Devuelve la casilla de la primera que encuentra, o -1 si el camino esta libre */
static int blocker(const ChessBoard *board, int from, int to) {
  int step = sign(to % 8 - from % 8) + 8 * sign(to / 8 - from / 8);
  for (int square = from + step; square != to; square += step) {
    if (board->piece_at[square] >= 0) {
      return square;
    }
  }
  return -1;
}

/* La casilla "square" esta atacada por alguna pieza del color "by_white"? */
static int attacked(const ChessBoard *board, int square, int by_white) {
  int first = by_white ? 0 : 16;
  for (int piece = first; piece < first + 16; piece++) {
    int from = board->square_of[piece];
    if (from < 0) {
      continue;
    }
    int df = square % 8 - from % 8;
    int dr = square / 8 - from / 8;
    int adf = abs(df);
    int adr = abs(dr);
    int straight = df == 0 || dr == 0;
    int diagonal = adf == adr;
    switch (board->kind_of[piece]) {
    case KIND_PEON:
      if (adf == 1 && dr == (by_white ? 1 : -1)) {
        return 1;
      }
      break;
    case KIND_CABALLO:
      if ((adf == 1 && adr == 2) || (adf == 2 && adr == 1)) {
        return 1;
      }
      break;
    case KIND_REY:
      if (adf <= 1 && adr <= 1) {
        return 1;
      }
      break;
    case KIND_TORRE:
      if (straight && blocker(board, from, square) < 0) {
        return 1;
      }
      break;
    case KIND_ALFIL:
      if (diagonal && blocker(board, from, square) < 0) {
        return 1;
      }
      break;
    case KIND_REINA:
      if ((straight || diagonal) && blocker(board, from, square) < 0) {
        return 1;
      }
      break;
    }
  }
  return 0;
}

/* ---------- movimiento de cada pieza ---------- */

/* Mensaje de jugada ilegal: "caballo_b1 no puede ir de b1 a b3 (motivo)" */
static int illegal(char *message, size_t size, int piece, int from, int to,
                   const char *why, const char *detail) {
  if (message == NULL) {
    return 0;
  }
  char from_name[3];
  char to_name[3];
  chess_square_name(from, from_name);
  chess_square_name(to, to_name);
  snprintf(message, size, "%s no puede ir de %s a %s (%s%s)",
           chess_piece_name(piece), from_name, to_name, why, detail);
  return 0;
}

/* Una torre, un alfil o una reina: el camino debe estar libre */
static int slide(const ChessBoard *board, int piece, int from, int to,
                 int straight, int diagonal, const char *rule, char *message,
                 size_t size) {
  int df = abs(to % 8 - from % 8);
  int dr = abs(to / 8 - from / 8);
  int is_straight = df == 0 || dr == 0;
  int is_diagonal = df == dr;

  if (!((straight && is_straight) || (diagonal && is_diagonal))) {
    return illegal(message, size, piece, from, to, rule, "");
  }
  int between = blocker(board, from, to);
  if (between >= 0) {
    char name[3];
    chess_square_name(between, name);
    return illegal(message, size, piece, from, to,
                   "hay una pieza en el camino, en ", name);
  }
  return 1;
}

static int pawn_ok(const ChessBoard *board, int piece, int from, int to,
                   char *message, size_t size) {
  const char *rule =
      "el peon avanza 1 casilla, o 2 desde su fila inicial, y solo captura en diagonal";
  int white = piece < 16;
  int df = to % 8 - from % 8;
  int dr = (to / 8 - from / 8) * (white ? 1 : -1); /* positivo = hacia adelante */
  int start_row = white ? 1 : 6;

  if (df == 0 && (dr == 1 || (dr == 2 && from / 8 == start_row))) {
    int between = blocker(board, from, to);
    if (between >= 0 || board->piece_at[to] >= 0) {
      char name[3];
      chess_square_name(between >= 0 ? between : to, name);
      return illegal(message, size, piece, from, to,
                     "el peon no captura de frente, hay una pieza en ", name);
    }
    return 1;
  }
  if ((df == 1 || df == -1) && dr == 1) {
    if (board->piece_at[to] >= 0) {
      return 1; /* captura en diagonal (de que color es se revisa antes) */
    }
    if (to == board->en_passant) {
      return 1; /* captura al paso */
    }
  }
  return illegal(message, size, piece, from, to, rule, "");
}

/* Enroque: el rey se mueve 2 casillas y la torre pasa al otro lado */
static int castle_ok(const ChessBoard *board, int piece, int from, int to,
                     char *message, size_t size) {
  int white = piece < 16;
  int home = white ? 4 : 60;
  int kingside = to > from;
  int corner = kingside ? from + 3 : from - 4;

  if (from != home || board->moved[piece]) {
    return illegal(message, size, piece, from, to,
                   "el rey ya se movio, no puede enrocar", "");
  }
  int rook = board->piece_at[corner];
  if (rook < 0 || (rook < 16) != white || board->kind_of[rook] != KIND_TORRE ||
      board->moved[rook]) {
    return illegal(message, size, piece, from, to,
                   "la torre ya se movio, no puede enrocar", "");
  }
  int low = (from < corner ? from : corner) + 1;
  int high = from < corner ? corner : from;
  for (int square = low; square < high; square++) {
    if (board->piece_at[square] >= 0) {
      char name[3];
      chess_square_name(square, name);
      return illegal(message, size, piece, from, to,
                     "hay una pieza entre el rey y la torre, en ", name);
    }
  }
  if (attacked(board, from, !white)) {
    return illegal(message, size, piece, from, to,
                   "no se puede enrocar estando en jaque", "");
  }
  int crossed = (from + to) / 2;
  if (attacked(board, crossed, !white)) {
    char name[3];
    chess_square_name(crossed, name);
    return illegal(message, size, piece, from, to,
                   "el rey pasaria por una casilla atacada, ", name);
  }
  return 1;
}

/* El movimiento de la pieza es valido? (sin mirar todavia si deja al rey en jaque) */
static int movement_ok(const ChessBoard *board, int piece, int from, int to,
                       char *message, size_t size) {
  int df = abs(to % 8 - from % 8);
  int dr = abs(to / 8 - from / 8);

  switch (board->kind_of[piece]) {
  case KIND_PEON:
    return pawn_ok(board, piece, from, to, message, size);
  case KIND_TORRE:
    return slide(board, piece, from, to, 1, 0, "la torre se mueve en linea recta",
                 message, size);
  case KIND_ALFIL:
    return slide(board, piece, from, to, 0, 1, "el alfil se mueve en diagonal",
                 message, size);
  case KIND_REINA:
    return slide(board, piece, from, to, 1, 1,
                 "la reina se mueve en linea recta o en diagonal", message, size);
  case KIND_CABALLO:
    if ((df == 1 && dr == 2) || (df == 2 && dr == 1)) {
      return 1;
    }
    return illegal(message, size, piece, from, to, "el caballo se mueve en L", "");
  default: /* KIND_REY */
    if (df <= 1 && dr <= 1) {
      return 1;
    }
    if (dr == 0 && df == 2) {
      return castle_ok(board, piece, from, to, message, size);
    }
    return illegal(message, size, piece, from, to,
                   "el rey se mueve 1 casilla (o 2 para enrocar)", "");
  }
}

/* ---------- hacer la jugada ---------- */

static int is_promotion(const ChessBoard *board, int piece, int to) {
  return board->kind_of[piece] == KIND_PEON && (to / 8 == 0 || to / 8 == 7);
}

/* Hace la jugada en el tablero (ya se sabe que el movimiento es valido) */
static void apply_move(ChessBoard *board, int piece, int to, int promotion,
                       ChessMove *move) {
  int from = board->square_of[piece];
  int kind = board->kind_of[piece];

  move->captured = board->piece_at[to];
  move->captured_square = to;
  move->rook = -1;
  move->rook_from = -1;
  move->rook_to = -1;
  move->promoted = -1;

  /* captura al paso: el peon capturado esta al lado, no en la casilla destino */
  if (kind == KIND_PEON && move->captured < 0 && to % 8 != from % 8) {
    move->captured_square = (from / 8) * 8 + to % 8;
    move->captured = board->piece_at[move->captured_square];
  }
  if (move->captured >= 0) {
    board->square_of[move->captured] = -1;
    board->piece_at[move->captured_square] = -1;
  }

  /* enroque: tambien se mueve la torre */
  if (kind == KIND_REY && abs(to % 8 - from % 8) == 2) {
    int rook_from = to > from ? from + 3 : from - 4;
    int rook_to = (from + to) / 2;
    int rook = board->piece_at[rook_from];
    board->piece_at[rook_from] = -1;
    board->piece_at[rook_to] = rook;
    board->square_of[rook] = rook_to;
    board->moved[rook] = 1;
    move->rook = rook;
    move->rook_from = rook_from;
    move->rook_to = rook_to;
  }

  board->piece_at[from] = -1;
  board->piece_at[to] = piece;
  board->square_of[piece] = to;
  board->moved[piece] = 1;

  if (is_promotion(board, piece, to)) {
    board->kind_of[piece] = promotion >= 0 ? promotion : KIND_REINA;
    move->promoted = board->kind_of[piece];
  }

  board->en_passant = (kind == KIND_PEON && abs(to - from) == 16) ? (from + to) / 2 : -1;
  board->halfmove = (kind == KIND_PEON || move->captured >= 0) ? 0 : board->halfmove + 1;
  board->white_to_move = !board->white_to_move;
}

/*
 * Revisa toda la jugada sin cambiar el tablero. Si es legal devuelve 1 y,
 * si se pide, deja en "after" como queda la posicion y en "move" lo que paso.
 */
static int try_move(const ChessBoard *board, int piece, int to, int promotion,
                    ChessBoard *after, ChessMove *move, char *message, size_t size) {
  int from = board->square_of[piece];
  int white = piece < 16;

  if (from < 0) {
    if (message != NULL) {
      snprintf(message, size, "%s ya fue capturada", chess_piece_name(piece));
    }
    return 0;
  }
  if (white != board->white_to_move) {
    if (message != NULL) {
      snprintf(message, size, "no es el turno de las %s, le toca a las %s",
               white ? "blancas" : "negras", white ? "negras" : "blancas");
    }
    return 0;
  }
  if (to == from) {
    return illegal(message, size, piece, from, to, "ya esta en esa casilla", "");
  }

  int target = board->piece_at[to];
  if (target >= 0 && (target < 16) == white) {
    return illegal(message, size, piece, from, to, "ahi esta su propia pieza ",
                   chess_piece_name(target));
  }
  if (promotion >= 0 && !is_promotion(board, piece, to)) {
    return illegal(message, size, piece, from, to,
                   "solo un peon que llega a la ultima fila puede coronar", "");
  }
  if (!movement_ok(board, piece, from, to, message, size)) {
    return 0;
  }

  /* se prueba la jugada: el rey propio no puede quedar en jaque */
  ChessBoard trial;
  ChessMove done;
  copy_position(&trial, board);
  apply_move(&trial, piece, to, promotion, &done);
  if (attacked(&trial, trial.square_of[king_of(white)], !white)) {
    return illegal(message, size, piece, from, to,
                   board->in_check ? "su rey esta en jaque y esa jugada no lo salva"
                                   : "esa jugada deja a su rey en jaque",
                   "");
  }

  if (after != NULL) {
    copy_position(after, &trial);
  }
  if (move != NULL) {
    *move = done;
  }
  return 1;
}

/* ---------- fin de la partida ---------- */

/* Quien tiene el turno puede hacer alguna jugada legal? */
static int has_legal_move(const ChessBoard *board) {
  int first = board->white_to_move ? 0 : 16;
  for (int piece = first; piece < first + 16; piece++) {
    if (board->square_of[piece] < 0) {
      continue;
    }
    for (int to = 0; to < CHESS_SQUARES; to++) {
      if (try_move(board, piece, to, -1, NULL, NULL, NULL, 0)) {
        return 1;
      }
    }
  }
  return 0;
}

/* Rey solo, rey y un alfil o caballo, o solo alfiles de un mismo color */
static int insufficient_material(const ChessBoard *board) {
  int minors = 0;
  int bishops = 0;
  int bishop_color[2] = {0, 0};

  for (int piece = 0; piece < CHESS_PIECES; piece++) {
    int square = board->square_of[piece];
    if (square < 0 || board->kind_of[piece] == KIND_REY) {
      continue;
    }
    switch (board->kind_of[piece]) {
    case KIND_CABALLO:
      minors++;
      break;
    case KIND_ALFIL:
      minors++;
      bishops++;
      bishop_color[(square % 8 + square / 8) % 2] = 1;
      break;
    default:
      return 0; /* un peon, una torre o una reina siempre bastan */
    }
  }
  if (minors <= 1) {
    return 1;
  }
  return bishops == minors && !(bishop_color[0] && bishop_color[1]);
}

const char *chess_status_text(const ChessBoard *board) {
  /* el que acaba de mover es el contrario de a quien le toca */
  int winner_white = !board->white_to_move;
  switch (board->status) {
  case GAME_MATE:
    return winner_white ? "jaque mate, ganan las blancas" : "jaque mate, ganan las negras";
  case GAME_STALEMATE:
    return "tablas por ahogado (no hay jugadas legales y el rey no esta en jaque)";
  case GAME_INSUFFICIENT:
    return "tablas por material insuficiente";
  case GAME_REPETITION:
    return "tablas por repeticion (la misma posicion 3 veces)";
  case GAME_FIFTY:
    return "tablas por la regla de las 50 jugadas";
  default:
    return "";
  }
}

int chess_move(ChessBoard *board, int piece, int to, int promotion,
               ChessMove *move, char *message, size_t size) {
  if (board->status != GAME_ON) {
    snprintf(message, size, "la partida ya termino: %s", chess_status_text(board));
    return 0;
  }

  ChessBoard after;
  ChessMove done;
  if (!try_move(board, piece, to, promotion, &after, &done, message, size)) {
    return 0;
  }

  /* la jugada es legal: se hace (se conserva la lista de repeticiones) */
  copy_position(board, &after);
  if (move != NULL) {
    *move = done;
  }

  int white = board->white_to_move;
  board->in_check = attacked(board, board->square_of[king_of(white)], !white);
  if (board->history_count < CHESS_MAX_HISTORY) {
    board->history[board->history_count++] = position_key(board);
  }

  if (!has_legal_move(board)) {
    board->status = board->in_check ? GAME_MATE : GAME_STALEMATE;
  } else if (insufficient_material(board)) {
    board->status = GAME_INSUFFICIENT;
  } else {
    int repeated = 0;
    unsigned long long key = board->history[board->history_count - 1];
    for (int i = 0; i < board->history_count; i++) {
      repeated += board->history[i] == key;
    }
    if (repeated >= 3) {
      board->status = GAME_REPETITION;
    } else if (board->halfmove >= 100) {
      board->status = GAME_FIFTY;
    }
  }
  return 1;
}