/*
 * todo — command-line task list.
 *
 *   todo add "buy milk"       add a task
 *   todo list                 everything
 *   todo list --open          only unfinished
 *   todo done 2               tick it off
 *   todo rm 2                 delete it
 *   todo clear                delete finished tasks
 *   todo stats                counts
 *
 * Tasks live in one text file. Override its location with CTODO_FILE.
 */
#include "todo.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void usage(FILE *fp)
{
    fputs(
        "usage: todo <command> [arguments]\n"
        "\n"
        "  add <text>            add a task (quote it if it has spaces)\n"
        "  list [--all|--open|--done]\n"
        "  done <id>             mark a task finished\n"
        "  undo <id>             mark a task unfinished\n"
        "  toggle <id>           flip a task's state\n"
        "  rm <id>               delete a task\n"
        "  clear [--done|--all]  delete finished tasks (default) or all\n"
        "  stats                 counts of open and finished tasks\n"
        "\n"
        "The task file is $CTODO_FILE, or .todo.tsv in your home directory.\n",
        fp);
}

/* Where the task file lives. Caller frees. */
static char *task_path(void)
{
    const char *override = getenv("CTODO_FILE");
    const char *home;
    char *path;
    size_t n;

    if (override && *override) {
        n = strlen(override);
        path = (char *)malloc(n + 1);
        if (!path) return NULL;
        memcpy(path, override, n + 1);
        return path;
    }

    home = getenv("HOME");
    if (!home || !*home) home = getenv("USERPROFILE");
    if (!home || !*home) home = ".";

    n = strlen(home) + strlen("/.todo.tsv") + 1;
    path = (char *)malloc(n);
    if (!path) return NULL;
    sprintf(path, "%s/.todo.tsv", home);
    return path;
}

static void print_task(const todo_task *task)
{
    printf("%3d [%c] %s\n", task->id, task->done ? 'x' : ' ', task->text);
}

/* Join argv[from..argc) with single spaces so quotes are optional. */
static char *join_args(int argc, char **argv, int from)
{
    int i;
    size_t total = 1;
    char *out;

    for (i = from; i < argc; i++) total += strlen(argv[i]) + 1;
    out = (char *)malloc(total);
    if (!out) return NULL;
    out[0] = '\0';
    for (i = from; i < argc; i++) {
        if (i > from) strcat(out, " ");
        strcat(out, argv[i]);
    }
    return out;
}

static int parse_id(const char *text)
{
    char *end = NULL;
    long value = strtol(text, &end, 10);
    if (end == text || *end != '\0' || value <= 0 || value > 1000000) return -1;
    return (int)value;
}

int main(int argc, char **argv)
{
    todo_list list;
    char error[256];
    char *path;
    int status = 0;

    if (argc < 2) {
        usage(stderr);
        return 1;
    }
    if (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0) {
        usage(stdout);
        return 0;
    }

    path = task_path();
    if (!path) {
        fputs("todo: out of memory\n", stderr);
        return 1;
    }

    todo_init(&list);
    if (!todo_load(&list, path, error, sizeof error)) {
        /* A missing file just means "no tasks yet"; anything else is fatal. */
        if (strstr(error, "cannot read") == NULL) {
            fprintf(stderr, "todo: %s\n", error);
            free(path);
            return 1;
        }
    }

    if (strcmp(argv[1], "add") == 0) {
        char *text;
        int id;

        if (argc < 3) {
            fputs("todo: add needs some text\n", stderr);
            free(path);
            todo_free(&list);
            return 1;
        }
        text = join_args(argc, argv, 2);
        if (!text) {
            fputs("todo: out of memory\n", stderr);
            free(path);
            todo_free(&list);
            return 1;
        }
        id = todo_add(&list, text);
        free(text);
        if (id < 0) {
            fputs("todo: text is empty or too long\n", stderr);
            free(path);
            todo_free(&list);
            return 1;
        }
        printf("added #%d\n", id);
    } else if (strcmp(argv[1], "list") == 0) {
        int filter = TODO_FILTER_ALL;
        size_t i;

        if (argc > 2) {
            if (strcmp(argv[2], "--open") == 0) filter = TODO_FILTER_OPEN;
            else if (strcmp(argv[2], "--done") == 0) filter = TODO_FILTER_DONE;
            else if (strcmp(argv[2], "--all") != 0) {
                fprintf(stderr, "todo: unknown filter %s\n", argv[2]);
                free(path);
                todo_free(&list);
                return 1;
            }
        }
        if (todo_count(&list, filter) == 0) {
            puts("nothing to show");
        } else {
            for (i = 0; i < list.count; i++) {
                todo_task *task = &list.items[i];
                if (filter == TODO_FILTER_OPEN && task->done) continue;
                if (filter == TODO_FILTER_DONE && !task->done) continue;
                print_task(task);
            }
        }
    } else if (strcmp(argv[1], "done") == 0 || strcmp(argv[1], "undo") == 0 ||
               strcmp(argv[1], "toggle") == 0) {
        int id;

        if (argc < 3 || (id = parse_id(argv[2])) < 0) {
            fprintf(stderr, "todo: %s needs a task id\n", argv[1]);
            free(path);
            todo_free(&list);
            return 1;
        }
        if (strcmp(argv[1], "done") == 0) {
            if (!todo_set_done(&list, id, 1)) status = 1;
        } else if (strcmp(argv[1], "undo") == 0) {
            if (!todo_set_done(&list, id, 0)) status = 1;
        } else {
            if (!todo_toggle(&list, id)) status = 1;
        }
        if (status) fprintf(stderr, "todo: no task #%d\n", id);
        else printf("%s #%d\n", argv[1], id);
    } else if (strcmp(argv[1], "rm") == 0) {
        int id;

        if (argc < 3 || (id = parse_id(argv[2])) < 0) {
            fputs("todo: rm needs a task id\n", stderr);
            free(path);
            todo_free(&list);
            return 1;
        }
        if (todo_remove(&list, id)) printf("deleted #%d\n", id);
        else {
            fprintf(stderr, "todo: no task #%d\n", id);
            status = 1;
        }
    } else if (strcmp(argv[1], "clear") == 0) {
        size_t removed;
        int filter = TODO_FILTER_DONE;

        if (argc > 2) {
            if (strcmp(argv[2], "--all") == 0) filter = TODO_FILTER_ALL;
            else if (strcmp(argv[2], "--done") != 0) {
                fprintf(stderr, "todo: unknown filter %s\n", argv[2]);
                free(path);
                todo_free(&list);
                return 1;
            }
        }
        removed = todo_remove_all(&list, filter);
        printf("removed %lu task(s)\n", (unsigned long)removed);
    } else if (strcmp(argv[1], "stats") == 0) {
        printf("open     %lu\n", (unsigned long)todo_count(&list, TODO_FILTER_OPEN));
        printf("done     %lu\n", (unsigned long)todo_count(&list, TODO_FILTER_DONE));
        printf("total    %lu\n", (unsigned long)todo_count(&list, TODO_FILTER_ALL));
        printf("file     %s\n", path);
    } else {
        fprintf(stderr, "todo: unknown command %s\n", argv[1]);
        usage(stderr);
        free(path);
        todo_free(&list);
        return 1;
    }

    if (!todo_save(&list, path, error, sizeof error)) {
        fprintf(stderr, "todo: %s\n", error);
        status = 1;
    }

    free(path);
    todo_free(&list);
    return status;
}