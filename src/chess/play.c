#include "play.h"

#include "chess.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

/* Modo de juego: blancas y negras escriben sus jugadas por turnos */

static char piece_letter(const ChessBoard *board, int piece) {
  static const char letters[] = {'P', 'T', 'C', 'A', 'D', 'R'};
  char letter = letters[board->kind_of[piece]];
  return chess_piece_is_white(piece) ? letter : (char)tolower(letter);
}

/* Dibuja el tablero: mayusculas = blancas, minusculas = negras */
static void print_board(const ChessBoard *board) {
  printf("\n");
  for (int rank = 7; rank >= 0; rank--) {
    printf("  %d ", rank + 1);
    for (int file = 0; file < 8; file++) {
      int piece = board->piece_at[rank * 8 + file];
      printf(" %c", piece < 0 ? '.' : piece_letter(board, piece));
    }
    printf("\n");
  }
  printf("\n     a b c d e f g h\n\n");
}

static void print_help(void) {
  printf("Escriba la jugada asi:   peon_b5 e4     (o: peon_b5 hacia e4)\n");
  printf("Para coronar un peon:    peon_b5 e8 reina   (reina, torre, alfil o caballo)\n");
  printf("Para enrocar se mueve el rey 2 casillas:   rey_b g1\n");
  printf("Otros comandos:  tablero   ayuda   salir\n");
  printf("Blancas = _b (mayusculas),  negras = _n (minusculas)\n\n");
}

int play_interactive(void) {
  ChessBoard board;
  chess_board_init(&board);

  printf("=== Dapson: modo de dos jugadores ===\n");
  print_help();
  print_board(&board);

  char line[128];
  while (board.status == GAME_ON) {
    printf("Turno de las %s > ", board.white_to_move ? "blancas" : "negras");
    fflush(stdout);
    if (fgets(line, sizeof(line), stdin) == NULL) {
      break; /* fin de la entrada */
    }

    /* palabras de la jugada; "hacia" y "como" son opcionales y se ignoran */
    char word[5][64];
    int words = 0;
    char *text = strtok(line, " \t\r\n");
    while (text != NULL && words < 5) {
      if (strcmp(text, "hacia") != 0 && strcmp(text, "como") != 0) {
        snprintf(word[words++], sizeof(word[0]), "%s", text);
      }
      text = strtok(NULL, " \t\r\n");
    }
    if (words == 0) {
      continue;
    }
    if (strcmp(word[0], "salir") == 0) {
      break;
    }
    if (strcmp(word[0], "tablero") == 0) {
      print_board(&board);
      continue;
    }
    if (strcmp(word[0], "ayuda") == 0) {
      print_help();
      continue;
    }
    if (words < 2 || words > 3) {
      printf("No entendi. Escriba por ejemplo: peon_b5 e4\n");
      continue;
    }

    int piece = chess_piece_from_name(word[0]);
    int to = chess_square_from_name(word[1]);
    int promotion = -1;
    if (piece < 0) {
      printf("La pieza '%s' no existe. Ejemplos: peon_b5, caballo_n1, reina_b\n", word[0]);
      continue;
    }
    if (to < 0) {
      printf("La casilla '%s' no existe (van de a1 a h8).\n", word[1]);
      continue;
    }
    if (words == 3) {
      promotion = chess_promotion_from_name(word[2]);
      if (promotion < 0) {
        printf("Para coronar use reina, torre, alfil o caballo.\n");
        continue;
      }
    }

    char message[160];
    if (!chess_play(&board, piece, to, promotion, message, sizeof(message))) {
      printf("Jugada ilegal: %s\n", message);
      continue;
    }
    print_board(&board);
  }
  return 1;
}