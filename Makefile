CC        := gcc
FLEX      := flex
BISON     := bison

SRC_DIR   := src
INC_DIR   := include
EX_DIR    := examples
BUILD_DIR := build
CFLAGS    := -Wall -Wextra -std=c11 -D_POSIX_C_SOURCE=200809L -O2 -I$(INC_DIR) -I$(BUILD_DIR)
LDFLAGS   :=

TARGET    := dapson

# Todos los .c de src/ y de sus carpetas (ast, chess, lexer, parser, semantic, runtime)
SOURCES   := $(wildcard $(SRC_DIR)/*.c \
                        $(SRC_DIR)/ast/*.c \
                        $(SRC_DIR)/blender/*.c \
                        $(SRC_DIR)/chess/*.c \
                        $(SRC_DIR)/lexer/*.c \
                        $(SRC_DIR)/parser/*.c \
                        $(SRC_DIR)/semantic/*.c \
                        $(SRC_DIR)/runtime/*.c)
HEADERS   := $(wildcard $(INC_DIR)/*.h $(SRC_DIR)/*/*.h)
OBJS      := $(patsubst $(SRC_DIR)/%.c,$(BUILD_DIR)/%.o,$(SOURCES))

LEX_SRC   := $(SRC_DIR)/lexer/lexer.l
YACC_SRC  := $(SRC_DIR)/parser/parser.y

# Archivos generados por Bison y Flex
BISON_C   := $(BUILD_DIR)/parser.tab.c
BISON_H   := $(BUILD_DIR)/parser.tab.h
LEX_C     := $(BUILD_DIR)/lex.yy.c

OBJS      += $(BUILD_DIR)/parser.tab.o $(BUILD_DIR)/lex.yy.o

.PHONY: all clean debug ajedrez errores-ajedrez ejemplos blender jugar

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) $(LDFLAGS) -o $@

# Archivos C normales (src/*.c y src/*/*.c)
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c $(HEADERS) | $(BUILD_DIR)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

# Bison: parser.y -> parser.tab.c / parser.tab.h
$(BISON_C) $(BISON_H): $(YACC_SRC) | $(BUILD_DIR)
	$(BISON) -d -o $(BISON_C) $(YACC_SRC)

$(BUILD_DIR)/parser.tab.o: $(BISON_C) $(HEADERS) | $(BUILD_DIR)
	$(CC) $(CFLAGS) -Wno-unused-function -c $(BISON_C) -o $@

# Flex: lexer.l -> lex.yy.c (necesita los tokens que genera Bison)
$(LEX_C): $(LEX_SRC) $(BISON_H) | $(BUILD_DIR)
	$(FLEX) -o $(LEX_C) $(LEX_SRC)

$(BUILD_DIR)/lex.yy.o: $(LEX_C) $(HEADERS) | $(BUILD_DIR)
	$(CC) $(CFLAGS) -Wno-unused-function -Wno-sign-compare -c $(LEX_C) -o $@

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

# make debug   -> corre el ejemplo 1 mostrando AST, tabla del AST y tabla de simbolos
debug: $(TARGET)
	./$(TARGET) -d $(EX_DIR)/ejemplo_01_mate_pastor.dap

# make ajedrez -> una partida de ejemplo
ajedrez: $(TARGET)
	./$(TARGET) $(EX_DIR)/ejemplo_01_mate_pastor.dap

# make errores-ajedrez -> una jugada ilegal a proposito
errores-ajedrez: $(TARGET)
	./$(TARGET) $(EX_DIR)/errores_ajedrez.dap

# make ejemplos -> corre los 10 ejemplos de ajedrez
ejemplos: $(TARGET)
	@for f in $(EX_DIR)/ejemplo_*.dap; do echo "=== $$f"; ./$(TARGET) $$f || exit 1; done

# make blender -> genera el script de Blender de cada ejemplo en salida/
blender: $(TARGET)
	@mkdir -p salida
	@for f in $(EX_DIR)/ejemplo_*.dap; do \
	  n=$$(basename $$f .dap); \
	  ./$(TARGET) --blender salida/$$n.py $$f > /dev/null || exit 1; \
	  echo "salida/$$n.py"; \
	done

# make jugar -> dos personas juegan y se guarda salida/partida.py
jugar: $(TARGET)
	@mkdir -p salida
	./$(TARGET) --jugar --blender salida/partida.py

clean:
	rm -rf $(BUILD_DIR) $(TARGET) salida