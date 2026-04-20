# ===================================
# Compilateur et options
# ===================================
CC = gcc
CFLAGS = -Iinclude -Wall -Wextra -std=c11 -D_POSIX_C_SOURCE=200809L
LDFLAGS = -lm -lpthread

DEBUG ?= 1

ifeq ($(DEBUG), 1)
    CFLAGS += -g -DDEBUG
    MODE_MSG = Mode DEBUG active (Symboles GDB + Macros LOG)
else
    CFLAGS += -O3
    MODE_MSG = Mode RELEASE active (Optimisation -O3)
endif

# ===================================
# Dossiers
# ===================================
SRC_DIR = src
BUILD_DIR = build
ASSETS_DIR = assets

# ===================================
# Sources et Objets
# ===================================
COMMON_SRCS = $(wildcard $(SRC_DIR)/*.c)
COMMON_OBJS = $(patsubst $(SRC_DIR)/%.c, $(BUILD_DIR)/%.o, $(COMMON_SRCS))

MAIN_OBJ = $(BUILD_DIR)/main.o
SERVER_OBJ = $(BUILD_DIR)/server.o
CLIENT_OBJ = $(BUILD_DIR)/client.o
WORKER_OBJ = $(BUILD_DIR)/worker.o
WORKER_GAMEROOM_OBJ = $(BUILD_DIR)/worker_gameroom.o
SEEDER_OBJ = $(BUILD_DIR)/seedHistory.o


# ===================================
# Exécutables
# ===================================
CHESS_EXE = $(BUILD_DIR)/chess 
SERVER_EXE = $(BUILD_DIR)/server
CLIENT_EXE = $(BUILD_DIR)/client
WORKER_EXE = $(BUILD_DIR)/worker
WORKER_GAMEROOM_EXE = $(BUILD_DIR)/worker_gameroom
SEEDER_EXE = $(BUILD_DIR)/seeder

# ===================================
# Règles principales
# ===================================
all: print_mode $(CHESS_EXE) $(SERVER_EXE) $(CLIENT_EXE) $(WORKER_EXE) $(WORKER_GAMEROOM_EXE) $(SEEDER_EXE)

print_mode:
	@echo "-------------------------------------------"
	@echo "Building: $(MODE_MSG)"
	@echo "-------------------------------------------"

# Liaison de l'exécutable Chess
$(CHESS_EXE): $(MAIN_OBJ) $(COMMON_OBJS)
	$(CC) $^ -o $@ $(LDFLAGS)
	@if [ -d "$(ASSETS_DIR)" ]; then cp -r $(ASSETS_DIR) $(BUILD_DIR)/; fi

# Liaison de l'exécutable Server
$(SERVER_EXE): $(SERVER_OBJ) $(COMMON_OBJS)
	$(CC) $^ -o $@ $(LDFLAGS)

# Liaison de l'exécutable Client
$(CLIENT_EXE): $(CLIENT_OBJ) $(COMMON_OBJS)
	$(CC) $^ -o $@ $(LDFLAGS)

# Liaison de l'exécutable Worker
$(WORKER_EXE): $(WORKER_OBJ) $(COMMON_OBJS)
	$(CC) $^ -o $@ $(LDFLAGS)

# Liaison de l'exécutable Worker (gameroom)
$(WORKER_GAMEROOM_EXE): $(WORKER_GAMEROOM_OBJ) $(COMMON_OBJS)
	$(CC) $^ -o $@ $(LDFLAGS)

$(SEEDER_EXE): $(SEEDER_OBJ) $(COMMON_OBJS)
	$(CC) $^ -o $@ $(LDFLAGS)

# Compilation des fichiers objets depuis le dossier src/
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

# Compilation des fichiers objets à la racine (main.c, server.c, client.c)
$(BUILD_DIR)/%.o: %.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

# Création du dossier build
$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

# Nettoyage
clean:
	rm -rf $(BUILD_DIR)

.PHONY: all clean print_mode