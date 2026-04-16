#include "list.h"
#include "utils.h"
#include <string.h>
#include <stdio.h>

#define INITIAL_CAPACITY 10

bool list_init(List *l, size_t element_size) {
    if (l == NULL || element_size == 0) return false;

    l->element_size = element_size;
    l->length = 0;
    l->capacity = INITIAL_CAPACITY;
    l->tab = CHECK_NULL(
        malloc(l->capacity * l->element_size), 
        "An error occurred during list initialization: memory allocation failed"
    );

    return l->tab != NULL;
}

bool list_resize(List *l) {
    size_t new_capacity = l->capacity * 2;
    void *new_tab = CHECK_NULL(
        realloc(l->tab, new_capacity * l->element_size),
        "An error occurred during list reallocation: memory reallocation failed"
    );
    
    if (new_tab == NULL) return false;

    l->tab = new_tab;
    l->capacity = new_capacity;
    return true;
}

bool list_is_empty(List *l) {
    return (l == NULL || l->length == 0);
}

bool list_append(List *l, void *value) {
    if (l == NULL || value == NULL) return false;

    if (l->length >= l->capacity) {
        if (!list_resize(l)) return false;
    }

    void *target = (char *)l->tab + (l->length * l->element_size);
    memcpy(target, value, l->element_size);
    
    l->length++;
    return true;
}

bool list_insert(List *l, void *value, unsigned int index) {
    if (l == NULL || value == NULL || index > l->length) return false;

    if (l->length >= l->capacity) {
        if (!list_resize(l)) return false;
    }

    void *target = (char *)l->tab + (index * l->element_size);
    
    if (index < l->length) {
        size_t num_elements_to_move = l->length - index;
        memmove((char *)target + l->element_size, target, num_elements_to_move * l->element_size);
    }

    memcpy(target, value, l->element_size);
    l->length++;
    return true;
}

bool list_pop(List *l, void *buffer, int index) {
    if (l == NULL || index < 0 || (size_t)index >= l->length) return false;

    void *source = (char *)l->tab + (index * l->element_size);

    if (buffer != NULL) {
        memcpy(buffer, source, l->element_size);
    }

    if ((size_t)index < l->length - 1) {
        size_t num_elements_to_move = l->length - index - 1;
        memmove(source, (char *)source + l->element_size, num_elements_to_move * l->element_size);
    }

    l->length--;
    return true;
}

bool list_remove(List *l, void *value) {
    if (l == NULL || value == NULL) return false;
    size_t i = 0;
    bool result = false;
    while (i < l->length && !result) {
        void *current = (char *)l->tab + (i * l->element_size);
        if (memcmp(current, value, l->element_size) == 0) {
            result = list_pop(l, NULL, (int)i);
        }
        i++;
    }
    return result;
}

bool list_get(List *l, void *buffer, int index) {
    if (l == NULL || buffer == NULL || index < 0 || (size_t)index >= l->length) return false;

    void *source = (char *)l->tab + (index * l->element_size);
    memcpy(buffer, source, l->element_size);
    return true;
}

void *list_get_pointer(List *l, int index) {
    if (l == NULL || l->tab == NULL) {
        return NULL;
    }

    if (index < 0 || (size_t)index >= l->length) {
        return NULL;
    }

    return (char *)l->tab + (index * l->element_size);
}

bool list_set(List *l, void *value, int index) {
    if (l == NULL || value == NULL || index < 0 || (size_t)index >= l->length) {
        return false;
    }

    void *target = (char *)l->tab + (index * l->element_size);
    
    memcpy(target, value, l->element_size);

    return true;
}

void list_clear(List *l) {
    if (l != NULL) l->length = 0;
}

void list_print(List *l) {
    if (l == NULL) return;
    printf("List: Length=%zu, Capacity=%zu, ElemSize=%zu bytes\n", 
            l->length, l->capacity, l->element_size);
}

void list_free(List *l) {
    if (l != NULL && l->tab != NULL) {
        free(l->tab);
        l->tab = NULL;
        l->length = 0;
        l->capacity = 0;
    }
}