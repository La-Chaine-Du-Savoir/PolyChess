#ifndef LIST_H
#define LIST_H

#include <stdbool.h>
#include <stdlib.h>

/**
 * @struct List
 * @brief Structure de tableau dynamique générique.
 * Stocke les éléments de manière contiguë en mémoire.
 */
typedef struct {
    void *tab;
    size_t element_size;
    size_t capacity;
    size_t length;
} List;

/**
 * @brief Initialise une liste vide.
 * @param l Pointeur vers la liste à initialiser.
 * @param element_size Taille de l'élément à stocker (ex: sizeof(int) ou sizeof(Move)).
 * @return true si l'allocation initiale a réussi, false sinon.
 */
bool list_init(List *l, size_t element_size);

/**
 * @brief Vérifie si la liste est vide.
 * @param l Pointeur vers la liste.
 * @return true si la longueur est égale à 0.
 */
bool list_is_empty(List *l);

/**
 * @brief Ajoute un élément à la fin de la liste.
 * @param l Pointeur vers la liste.
 * @param value Pointeur vers la donnée à copier.
 * @return true si l'ajout a réussi.
 * @note La donnée est copiée octet par octet dans la liste.
 */
bool list_append(List *l, void *value);

/**
 * @brief Insère un élément à un index spécifique.
 * @param l Pointeur vers la liste.
 * @param value Pointeur vers la donnée à copier.
 * @param index Position d'insertion (doit être <= length).
 * @return true si l'insertion a réussi.
 */
bool list_insert(List *l, void *value, unsigned int index);

/**
 * @brief Supprime et récupère un élément à un index donné.
 * @param l Pointeur vers la liste.
 * @param buffer Pointeur vers la zone mémoire où copier l'élément (optionnel, peut être NULL).
 * @param index Position de l'élément à retirer.
 * @return true si l'index était valide.
 */
bool list_pop(List *l, void *buffer, int index);

/**
 * @brief Supprime et récupère un élément à un index donné.
 * @param l Pointeur vers la liste.
 * @param value Pointeur vers la donnée à supprimer.
 * @return true si l'index était valide.
 */
bool list_remove(List *l, void *value);

/**
 * @brief Accède à un élément de la liste sans le supprimer.
 * @param l Pointeur vers la liste.
 * @param buffer Pointeur vers la zone mémoire qui recevra la copie de l'élément.
 * @param index Position de l'élément souhaité.
 * @return true si l'index est valide.
 */
bool list_get(List *l, void *buffer, int index);

/**
 * @brief Renvoie un pointeur direct vers un élément
 * * @param l Pointeur vers la liste.
 * @param index Position de l'élément souhaité.
 * @return Un pointeur (void *) vers l'élément, ou NULL si la liste est vide ou l'index invalide.
 */
void *list_get_pointer(List *l, int index);

/**
 * @brief Remplace (écrase) la valeur d'un élément à un index spécifique.
 * @param l Pointeur vers la liste.
 * @param value Pointeur vers la nouvelle donnée à copier.
 * @param index Position de l'élément à modifier (doit être < length).
 * @return true si l'index est valide et le remplacement a réussi, false sinon.
 */
bool list_set(List *l, void *value, int index);

/**
 * @brief Réinitialise la liste à zéro sans libérer la mémoire interne.
 * @param l Pointeur vers la liste.
 */
void list_clear(List *l);

/**
 * @brief Affiche les informations de debug de la liste (capacité, taille, adresses).
 * @param l Pointeur vers la liste.
 */
void list_print(List *l);

/**
 * @brief Libère toute la mémoire interne allouée par la liste.
 * @param l Pointeur vers la liste.
 */
void list_free(List *l);

#endif