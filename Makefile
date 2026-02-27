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
# Sources et objets
# ===================================
# On récupère main.c à la racine + tous les .c dans src/
SRCS = main.c $(wildcard $(SRC_DIR)/*.c)

# On transforme la liste des .c en .o, en les plaçant dans le dossier build
OBJS = $(SRCS:%.c=$(BUILD_DIR)/%.o)

# ===================================
# Exécutable
# ===================================
EXE = $(BUILD_DIR)/chess 

# ===================================
# Règles principales
# ===================================
all: $(EXE)

# Liaison de l'exécutable
$(EXE): $(OBJS) | $(BUILD_DIR)
	$(CC) $(OBJS) -o $@ $(LDFLAGS)
	@# Copie des assets seulement si le dossier existe
	@if [ -d "$(ASSETS_DIR)" ]; then cp -r $(ASSETS_DIR) $(BUILD_DIR)/; fi

# Compilation des fichiers objets (.o)
# La règle gère aussi bien le main.c que ceux dans src/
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