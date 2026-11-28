#include "todo.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------------------------------------------------------------- memory -- */

static void *xrealloc(void *p, size_t n)
{
    void *q = realloc(p, n ? n : 1);
    if (!q) {
        fputs("todo: out of memory\n", stderr);
        exit(1);
    }
    return q;
}

/* ---------------------------------------------------------------- basics -- */

void todo_init(todo_list *list)
{
    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
    list->next_id = 1;
}

void todo_free(todo_list *list)
{
    free(list->items);
    todo_init(list);
}

todo_task *todo_find(todo_list *list, int id)
{
    size_t i;
    for (i = 0; i < list->count; i++) {
        if (list->items[i].id == id) return &list->items[i];
    }
    return NULL;
}

static int is_blank(const char *text)
{
    for (; *text; text++) {
        if (*text != ' ' && *text != '\t' && *text != '\n' && *text != '\r') return 0;
    }
    return 1;
}

int todo_add(todo_list *list, const char *text)
{
    const char *start;
    size_t len;
    todo_task *task;

    if (!text || is_blank(text)) return -1;

    /* Trim surrounding blanks but keep any newlines inside the text. */
    start = text;
    while (*start == ' ' || *start == '\t' || *start == '\r' || *start == '\n') start++;
    len = strlen(start);
    while (len > 0) {
        char last = start[len - 1];
        if (last == ' ' || last == '\t' || last == '\r' || last == '\n') len--;
        else break;
    }
    if (len == 0 || len >= TODO_TEXT_MAX) return -1;

    if (list->count == list->capacity) {
        size_t cap = list->capacity ? list->capacity * 2 : 16;
        list->items = (todo_task *)xrealloc(list->items, cap * sizeof(todo_task));
        list->capacity = cap;
    }

    task = &list->items[list->count];
    task->id = list->next_id++;
    task->done = 0;
    memcpy(task->text, start, len);
    task->text[len] = '\0';
    list->count++;
    return task->id;
}

int todo_set_done(todo_list *list, int id, int done)
{
    todo_task *task = todo_find(list, id);
    if (!task) return 0;
    task->done = done ? 1 : 0;
    return 1;
}

int todo_toggle(todo_list *list, int id)
{
    todo_task *task = todo_find(list, id);
    if (!task) return 0;
    task->done = !task->done;
    return 1;
}

int todo_remove(todo_list *list, int id)
{
    size_t i;
    for (i = 0; i < list->count; i++) {
        if (list->items[i].id == id) {
            memmove(&list->items[i], &list->items[i + 1],
                    (list->count - i - 1) * sizeof(todo_task));
            list->count--;
            return 1;
        }
    }
    return 0;
}

static int matches_filter(const todo_task *task, int filter)
{
    if (filter == TODO_FILTER_ALL) return 1;
    if (filter == TODO_FILTER_OPEN) return !task->done;
    if (filter == TODO_FILTER_DONE) return task->done;
    return 0;
}

size_t todo_count(const todo_list *list, int filter)
{
    size_t i, n = 0;
    for (i = 0; i < list->count; i++) {
        if (matches_filter(&list->items[i], filter)) n++;
    }
    return n;
}

size_t todo_remove_all(todo_list *list, int filter)
{
    size_t read, write = 0, removed = 0;

    for (read = 0; read < list->count; read++) {
        if (matches_filter(&list->items[read], filter)) {
            removed++;
            continue;
        }
        if (write != read) list->items[write] = list->items[read];
        write++;
    }
    list->count = write;
    return removed;
}

/* ----------------------------------------------------------- persistence -- */

/* Escape so a task stays on one line and a tab still separates fields. */
static void escape_field(const char *src, char *dst, size_t dst_size)
{
    size_t o = 0;

    for (; *src && o + 2 < dst_size; src++) {
        switch (*src) {
        case '\\': dst[o++] = '\\'; dst[o++] = '\\'; break;
        case '\t': dst[o++] = '\\'; dst[o++] = 't';  break;
        case '\n': dst[o++] = '\\'; dst[o++] = 'n';  break;
        case '\r': dst[o++] = '\\'; dst[o++] = 'r';  break;
        default:   dst[o++] = *src;                  break;
        }
    }
    dst[o] = '\0';
}

static void unescape_field(const char *src, char *dst, size_t dst_size)
{
    size_t o = 0;

    for (; *src && o + 1 < dst_size; src++) {
        if (*src == '\\' && src[1]) {
            src++;
            switch (*src) {
            case 't': dst[o++] = '\t'; break;
            case 'n': dst[o++] = '\n'; break;
            case 'r': dst[o++] = '\r'; break;
            case '\\': dst[o++] = '\\'; break;
            default:  dst[o++] = *src;  break;
            }
        } else {
            dst[o++] = *src;
        }
    }
    dst[o] = '\0';
}

int todo_save(const todo_list *list, const char *path, char *err, size_t err_size)
{
    FILE *fp = fopen(path, "wb");
    size_t i;
    char escaped[TODO_TEXT_MAX * 2];

    if (!fp) {
        if (err && err_size) sprintf(err, "cannot write %s", path);
        return 0;
    }

    /* Header line: format marker plus the next id, so ids never repeat. */
    fprintf(fp, "# todo v1\t%d\n", list->next_id);

    for (i = 0; i < list->count; i++) {
        escape_field(list->items[i].text, escaped, sizeof escaped);
        fprintf(fp, "%d\t%d\t%s\n", list->items[i].id, list->items[i].done, escaped);
    }

    if (fclose(fp) != 0) {
        if (err && err_size) sprintf(err, "cannot flush %s", path);
        return 0;
    }
    if (err && err_size) err[0] = '\0';
    return 1;
}

int todo_load(todo_list *list, const char *path, char *err, size_t err_size)
{
    FILE *fp = fopen(path, "rb");
    char line[TODO_TEXT_MAX * 2 + 64];
    int max_id = 0;
    int header_next_id = 0;

    todo_free(list);

    if (!fp) {
        if (err && err_size) sprintf(err, "cannot read %s", path);
        return 0;
    }

    if (!fgets(line, sizeof line, fp) || strncmp(line, "# todo v1", 9) != 0) {
        fclose(fp);
        if (err && err_size) sprintf(err, "%s is not a todo file", path);
        return 0;
    }
    {
        char *tab = strchr(line, '\t');
        if (tab) header_next_id = atoi(tab + 1);
    }

    while (fgets(line, sizeof line, fp)) {
        char *first, *second, *third;
        int id, done;
        char text[TODO_TEXT_MAX];
        size_t len;

        len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
            line[--len] = '\0';
        }
        if (len == 0 || line[0] == '#') continue;

        first = line;
        second = strchr(first, '\t');
        if (!second) continue;          /* malformed line: skip, do not abort */
        *second++ = '\0';
        third = strchr(second, '\t');
        if (!third) continue;
        *third++ = '\0';

        id = atoi(first);
        done = atoi(second);
        if (id <= 0) continue;

        unescape_field(third, text, sizeof text);
        if (is_blank(text)) continue;

        if (list->count == list->capacity) {
            size_t cap = list->capacity ? list->capacity * 2 : 16;
            list->items = (todo_task *)xrealloc(list->items, cap * sizeof(todo_task));
            list->capacity = cap;
        }
        list->items[list->count].id = id;
        list->items[list->count].done = done ? 1 : 0;
        strcpy(list->items[list->count].text, text);
        list->count++;
        if (id > max_id) max_id = id;
    }
    fclose(fp);

    list->next_id = header_next_id > max_id ? header_next_id : max_id + 1;
    if (list->next_id < 1) list->next_id = 1;
    if (err && err_size) err[0] = '\0';
    return 1;
}