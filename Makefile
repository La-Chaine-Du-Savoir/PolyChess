# ===================================
# Compilateur et options
# ===================================
CC = gcc
CFLAGS = -Iinclude -Wall -Wextra -std=c11
LDFLAGS = -lm

# ===================================
# Dossiers
# ===================================
SRC_DIR = src
BUILD_DIR = build
ASSETS_DIR = assets

# ===================================
# Sources
# ===================================
# Fichiers sources communs (dans src/)
COMMON_SRCS = $(wildcard $(SRC_DIR)/*.c)
COMMON_OBJS = $(COMMON_SRCS:%.c=$(BUILD_DIR)/%.o)

# Fichiers sources spécifiques aux points d'entrée
MAIN_SRC = main.c
SERVER_SRC = server.c

# Objets correspondants
MAIN_OBJ = $(BUILD_DIR)/main.o
SERVER_OBJ = $(BUILD_DIR)/server.o

# ===================================
# Exécutables
# ===================================
CHESS_EXE = $(BUILD_DIR)/chess 
SERVER_EXE = $(BUILD_DIR)/server

# ===================================
# Règles principales
# ===================================
all: $(CHESS_EXE) $(SERVER_EXE)

# Liaison de l'exécutable Chess
$(CHESS_EXE): $(MAIN_OBJ) $(COMMON_OBJS) | $(BUILD_DIR)
	$(CC) $^ -o $@ $(LDFLAGS)
	@if [ -d "$(ASSETS_DIR)" ]; then cp -r $(ASSETS_DIR) $(BUILD_DIR)/; fi

# Liaison de l'exécutable Server
$(SERVER_EXE): $(SERVER_OBJ) $(COMMON_OBJS) | $(BUILD_DIR)
	$(CC) $^ -o $@ $(LDFLAGS)

# Compilation des fichiers objets (.o) pour les fichiers dans src/
$(BUILD_DIR)/$(SRC_DIR)/%.o: $(SRC_DIR)/%.c | $(BUILD_DIR)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

# Compilation des fichiers objets à la racine (main.c, server.c)
$(BUILD_DIR)/%.o: %.c | $(BUILD_DIR)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

# Création du dossier build
$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

# Nettoyage
clean:
	rm -rf $(BUILD_DIR)

.PHONY: all clean