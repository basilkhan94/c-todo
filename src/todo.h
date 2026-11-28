/*
 * todo — a tiny in-memory task list with tab-separated persistence.
 */
#ifndef TODO_H
#define TODO_H

#include <stddef.h>

#define TODO_TEXT_MAX 512

#define TODO_FILTER_ALL    (-1)
#define TODO_FILTER_OPEN   0
#define TODO_FILTER_DONE   1

typedef struct {
    int id;
    int done;
    char text[TODO_TEXT_MAX];
} todo_task;

typedef struct {
    todo_task *items;
    size_t count;
    size_t capacity;
    int next_id;
} todo_list;

/* Filter argument for todo_count: TODO_FILTER_*. */

void todo_init(todo_list *list);
void todo_free(todo_list *list);

/* Add a task. Returns its new id, or -1 on bad input / out of memory. */
int todo_add(todo_list *list, const char *text);

/* Mark a task done/undone. Returns 1 when the id existed, 0 otherwise. */
int todo_set_done(todo_list *list, int id, int done);
int todo_toggle(todo_list *list, int id);

/* Delete one task. Returns 1 when the id existed. */
int todo_remove(todo_list *list, int id);

/* Delete every task in a filter group. Returns how many were removed. */
size_t todo_remove_all(todo_list *list, int filter);

/* Number of tasks matching a filter. */
size_t todo_count(const todo_list *list, int filter);

/* Find a task by id, or NULL. */
todo_task *todo_find(todo_list *list, int id);

/* Persistence. Return 1 on success; 0 on failure with a message in err. */
int todo_save(const todo_list *list, const char *path, char *err, size_t err_size);
int todo_load(todo_list *list, const char *path, char *err, size_t err_size);

#endif /* TODO_H */