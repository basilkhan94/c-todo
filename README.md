# c-todo

A tiny, dependency-free **command-line task list** in C99. One small library
(`todo.c`) plus a CLI (`main.c`). Tasks persist in a single text file.

## Features

- Add, list, complete, undo, toggle, delete tasks
- Filters: open / done / all
- `clear` finished tasks (or everything)
- `stats` summary
- **Safe text handling** — tabs, newlines and backslashes in task text survive
  a save/load round-trip (fields are escaped)
- Ids are never reused, even after a reload
- Malformed lines in the data file are skipped, not fatal
- Zero warnings under `-std=c99 -Wall -Wextra`

## Build

```sh
make            # builds ./todo and ./test_todo
make test
make clean
```

Or by hand:

```sh
gcc -std=c99 -Wall -Wextra -O2 -Isrc src/todo.c src/main.c -o todo
```

## Usage

```
todo add "buy milk"          add a task (quotes optional)
todo list                    show everything
todo list --open             only unfinished
todo list --done             only finished
todo done 2                  mark #2 finished
todo undo 2                  mark #2 unfinished
todo toggle 2                flip #2
todo rm 2                    delete #2
todo clear                   delete finished tasks
todo clear --all             delete everything
todo stats                   counts + file location
```

Example:

```
$ ./todo add "buy milk"
added #1
$ ./todo add "finish the C project"
added #2
$ ./todo done 1
done #1
$ ./todo list
  1 [x] buy milk
  2 [ ] finish the C project
$ ./todo stats
open     1
done     1
total    2
file     /home/you/.todo.tsv
```

## Where tasks are stored

`$CTODO_FILE` if set, otherwise `.todo.tsv` in `$HOME`
(`%USERPROFILE%` on Windows). The file is plain, tab-separated text:

```
# todo v1	3
1	1	buy milk
2	0	finish the C project
```

You can edit it by hand; the loader validates each row.

## Tests

[`tests/test_todo.c`](tests/test_todo.c) exercises add/count, length limits,
state changes, save/load round-trips (including embedded tab/newline/backslash),
empty files, missing files, malformed rows and id continuation.

```
$ ./test_todo
62 checks, 0 failure(s)
```

## License

MIT — see [LICENSE](LICENSE).
