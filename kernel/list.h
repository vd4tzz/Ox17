#pragma once

#include <stddef.h>

struct list {
    struct list *next;
    struct list *prev;
};

typedef struct list list_elem;

#define container_of(list_ptr, type, field)                                    \
    ((type *)((char *)list_ptr - offsetof(type, field)))

#define list_first_entry(list_ptr, type, field)                                \
    container_of((list_ptr)->next, type, field)

#define list_for_each_entry(list_ptr, type_ptr, field)                         \
    for (type_ptr = list_first_entry(list_ptr, typeof(*type_ptr), field);      \
         &type_ptr->field != (list_ptr);                                       \
         type_ptr                                                              \
         = container_of((type_ptr)->field.next, typeof(*type_ptr), field))

static inline void list_init(struct list *l)
{
    l->next = l;
    l->prev = l;
}

static inline bool list_empty(const struct list *l) { return l->next == l; }

static inline void list_add(struct list *l, list_elem *elem)
{
    elem->next       = l->next;
    l->next          = elem;
    elem->next->prev = elem;
    elem->prev       = l;
}

static inline void list_add_tail(struct list *l, list_elem *elem)
{
    elem->prev       = l->prev;
    l->prev          = elem;
    elem->prev->next = elem;
    elem->next       = l;
}

static inline void list_delete(list_elem *elem)
{
    elem->prev->next = elem->next;
    elem->next->prev = elem->prev;

    elem->next = elem->prev = nullptr;
}
