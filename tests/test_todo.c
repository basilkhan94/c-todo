#include "todo.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;
static int checks = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        checks++;                                                            \
        if (!(cond)) {                                                       \
            printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);           \
            failures++;                                                      \
        }                                                                    \
    } while (0)

static const char *TMP = "test_todo_tmp.tsv";

static void remove_tmp(void)
{
    remove(TMP);
}

static void test_add_and_count(void)
{
    todo_list list;
    int id1, id2, id3;

    todo_init(&list);
    CHECK(todo_count(&list, TODO_FILTER_ALL) == 0);

    id1 = todo_add(&list, "buy milk");
    id2 = todo_add(&list, "ship the thing");
    id3 = todo_add(&list, "  leading spaces are trimmed  ");

    CHECK(id1 == 1);
    CHECK(id2 == 2);
    CHECK(id3 == 3);
    CHECK(list.count == 3);
    CHECK(strcmp(list.items[2].text, "leading spaces are trimmed") == 0);
    CHECK(list.items[0].done == 0);

    CHECK(todo_add(&list, "") == -1);
    CHECK(todo_add(&list, "   \t\n ") == -1);
    CHECK(todo_add(&list, NULL) == -1);

    todo_free(&list);
}

static void test_long_text(void)
{
    todo_list list;
    char buffer[TODO_TEXT_MAX + 32];

    todo_init(&list);
    memset(buffer, 'a', sizeof buffer);
    buffer[TODO_TEXT_MAX - 1] = '\0';
    CHECK(todo_add(&list, buffer) == 1);            /* 511 chars: allowed */

    buffer[TODO_TEXT_MAX - 1] = 'a';
    buffer[TODO_TEXT_MAX] = '\0';
    CHECK(todo_add(&list, buffer) == -1);           /* 512 chars: too long */

    todo_free(&list);
}

static void test_state_changes(void)
{
    todo_list list;

    todo_init(&list);
    todo_add(&list, "one");
    todo_add(&list, "two");
    todo_add(&list, "three");

    CHECK(todo_count(&list, TODO_FILTER_OPEN) == 3);
    CHECK(todo_count(&list, TODO_FILTER_DONE) == 0);

    CHECK(todo_set_done(&list, 2, 1) == 1);
    CHECK(todo_count(&list, TODO_FILTER_OPEN) == 2);
    CHECK(todo_count(&list, TODO_FILTER_DONE) == 1);
    CHECK(todo_find(&list, 2)->done == 1);

    CHECK(todo_set_done(&list, 99, 1) == 0);
    CHECK(todo_toggle(&list, 2) == 1);
    CHECK(todo_find(&list, 2)->done == 0);
    CHECK(todo_toggle(&list, 99) == 0);

    CHECK(todo_remove(&list, 1) == 1);
    CHECK(todo_remove(&list, 1) == 0);
    CHECK(list.count == 2);
    CHECK(todo_find(&list, 1) == NULL);
    CHECK(todo_find(&list, 2) != NULL);

    CHECK(todo_set_done(&list, 2, 1) == 1);
    CHECK(todo_set_done(&list, 3, 1) == 1);
    CHECK(todo_remove_all(&list, TODO_FILTER_DONE) == 2);
    CHECK(list.count == 0);
    CHECK(todo_find(&list, 3) == NULL);

    todo_free(&list);
}

static void test_persistence_roundtrip(void)
{
    todo_list a, b;
    char error[256];

    remove_tmp();
    todo_init(&a);
    todo_add(&a, "plain task");
    todo_add(&a, "has\ta tab");
    todo_add(&a, "has\nan embedded newline");
    todo_add(&a, "has a back\\slash");
    todo_set_done(&a, 2, 1);

    CHECK(todo_save(&a, TMP, error, sizeof error) == 1);
    todo_free(&a);

    todo_init(&b);
    CHECK(todo_load(&b, TMP, error, sizeof error) == 1);
    CHECK(b.count == 4);
    CHECK(strcmp(b.items[0].text, "plain task") == 0);
    CHECK(strcmp(b.items[1].text, "has\ta tab") == 0);
    CHECK(strcmp(b.items[2].text, "has\nan embedded newline") == 0);
    CHECK(strcmp(b.items[3].text, "has a back\\slash") == 0);
    CHECK(b.items[0].done == 0);
    CHECK(b.items[1].done == 1);

    /* Ids must not be reused after reloading. */
    CHECK(b.next_id == 5);
    CHECK(todo_add(&b, "after reload") == 5);

    todo_free(&b);
    remove_tmp();
}

static void test_empty_roundtrip(void)
{
    todo_list a, b;
    char error[256];

    remove_tmp();
    todo_init(&a);
    CHECK(todo_save(&a, TMP, error, sizeof error) == 1);
    todo_free(&a);

    todo_init(&b);
    CHECK(todo_load(&b, TMP, error, sizeof error) == 1);
    CHECK(b.count == 0);
    CHECK(b.next_id == 1);
    CHECK(todo_add(&b, "first") == 1);
    todo_free(&b);
    remove_tmp();
}

static void test_load_missing_and_malformed(void)
{
    todo_list list;
    char error[256];
    FILE *fp;

    remove_tmp();
    todo_init(&list);
    CHECK(todo_load(&list, TMP, error, sizeof error) == 0);
    CHECK(strstr(error, "cannot read") != NULL);
    CHECK(list.count == 0);

    /* Not a todo file at all. */
    fp = fopen(TMP, "wb");
    if (fp) {
        fputs("hello world\n", fp);
        fclose(fp);
    }
    CHECK(todo_load(&list, TMP, error, sizeof error) == 0);
    CHECK(strstr(error, "not a todo file") != NULL);

    /* Valid header, some broken rows, two good rows. */
    fp = fopen(TMP, "wb");
    if (fp) {
        fputs("# todo v1\t42\n", fp);
        fputs("1\t0\tgood one\n", fp);
        fputs("this line is junk\n", fp);
        fputs("x\t0\tbad id\n", fp);
        fputs("3\t1\tgood two\n", fp);
        fputs("\n", fp);
        fputs("# comment\n", fp);
        fclose(fp);
    }
    CHECK(todo_load(&list, TMP, error, sizeof error) == 1);
    CHECK(list.count == 2);
    CHECK(strcmp(list.items[0].text, "good one") == 0);
    CHECK(strcmp(list.items[1].text, "good two") == 0);
    CHECK(list.items[1].done == 1);
    /* Header said 42, so ids continue from there. */
    CHECK(list.next_id == 42);

    todo_free(&list);
    remove_tmp();
}

static void test_next_id_from_data(void)
{
    todo_list list;
    char error[256];
    FILE *fp;

    remove_tmp();
    fp = fopen(TMP, "wb");
    if (fp) {
        fputs("# todo v1\t1\n", fp);   /* stale header, ids below beat it */
        fputs("7\t0\tseven\n", fp);
        fclose(fp);
    }
    todo_init(&list);
    CHECK(todo_load(&list, TMP, error, sizeof error) == 1);
    CHECK(list.next_id == 8);
    CHECK(todo_add(&list, "eight") == 8);
    todo_free(&list);
    remove_tmp();
}

int main(void)
{
    test_add_and_count();
    test_long_text();
    test_state_changes();
    test_persistence_roundtrip();
    test_empty_roundtrip();
    test_load_missing_and_malformed();
    test_next_id_from_data();

    printf("\n%d checks, %d failure(s)\n", checks, failures);
    return failures ? 1 : 0;
}