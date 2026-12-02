#ifndef CHESS_H
#define CHESS_H

#include <stddef.h>

/*
 * Ajedrez en Dapson.
 *
 * Piezas: 32, numeradas asi
 *   0..15  blancas (b)        16..31  negras (n)
 *   dentro de cada color: peon 1..8 = 0..7, torre 1..2 = 8..9,
 *   caballo 1..2 = 10..11, alfil 1..2 = 12..13, reina = 14, rey = 15
 * Casillas: 64, numeradas a1 = 0, b1 = 1, ... h1 = 7, a2 = 8, ... h8 = 63
 *
 * Una pieza conserva su nombre toda la partida: si peon_b5 corona, sigue
 * llamandose peon_b5 pero ahora se mueve como la pieza que eligio.
 */

#define CHESS_PIECES 32
#define CHESS_SQUARES 64
#define CHESS_MAX_HISTORY 8192

typedef enum {
  KIND_PEON,
  KIND_TORRE,
  KIND_CABALLO,
  KIND_ALFIL,
  KIND_REINA,
  KIND_REY
} PieceKind;

/* Como va la partida */
typedef enum {
  GAME_ON,           /* sigue                                     */
  GAME_MATE,         /* jaque mate                                */
  GAME_STALEMATE,    /* tablas por ahogado                        */
  GAME_INSUFFICIENT, /* tablas por material insuficiente          */
  GAME_REPETITION,   /* tablas por repeticion (3 veces)           */
  GAME_FIFTY         /* tablas por la regla de las 50 jugadas     */
} GameStatus;

typedef struct {
  int square_of[CHESS_PIECES];  /* casilla de cada pieza (-1 si fue capturada) */
  int piece_at[CHESS_SQUARES];  /* pieza de cada casilla (-1 si esta vacia)    */
  int kind_of[CHESS_PIECES];    /* tipo actual (cambia si un peon corona)      */
  int moved[CHESS_PIECES];      /* 1 si la pieza ya se movio (para enrocar)    */
  int white_to_move;            /* 1 = le toca a las blancas                   */
  int en_passant;               /* casilla de la captura al paso, o -1         */
  int halfmove;                 /* jugadas seguidas sin captura ni peon        */
  int in_check;                 /* el rey de quien tiene el turno esta en jaque */
  GameStatus status;
  int history_count;
  unsigned long long history[CHESS_MAX_HISTORY]; /* posiciones (para la repeticion) */
} ChessBoard;

/* Lo que paso en una jugada, para anotarlo en Blender y mostrarlo */
typedef struct {
  int captured;        /* pieza capturada, o -1                          */
  int captured_square; /* casilla donde estaba (distinta de "to" al paso) */
  int rook;            /* torre que se movio en un enroque, o -1         */
  int rook_from;
  int rook_to;
  int promoted;        /* tipo al que corono el peon, o -1               */
} ChessMove;

/* pieces.c: nombres, tipos y casillas */
int chess_piece_from_name(const char *name); /* "peon_b5" -> 4, o -1       */
const char *chess_piece_name(int piece);     /* 4 -> "peon_b5"             */
PieceKind chess_piece_kind(int piece);       /* el tipo con el que empieza  */
int chess_piece_is_white(int piece);
int chess_square_from_name(const char *name); /* "e4" -> 28, o -1          */
void chess_square_name(int square, char out[3]);
int chess_promotion_from_name(const char *name); /* "reina" -> KIND_REINA, o -1 */
const char *chess_kind_name(int kind);           /* KIND_REINA -> "reina"       */

/* board.c: el tablero y las reglas */
void chess_board_init(ChessBoard *board); /* posicion inicial, blancas primero */

/*
 * Mueve "piece" a la casilla "to" si la jugada es legal y devuelve 1.
 * "promotion" es el tipo al que corona un peon (o -1: reina). Si es ilegal
 * no cambia nada, devuelve 0 y deja en "message" el motivo.
 * Despues de la jugada, board->in_check y board->status dicen como queda.
 */
int chess_move(ChessBoard *board, int piece, int to, int promotion,
               ChessMove *move, char *message, size_t size);

/* Texto de como termino la partida ("jaque mate, ganan las blancas", ...) */
const char *chess_status_text(const ChessBoard *board);

/* game.c: una jugada completa: valida, la anota en Blender y la muestra */
int chess_play(ChessBoard *board, int piece, int to, int promotion,
               char *message, size_t size);

#endif