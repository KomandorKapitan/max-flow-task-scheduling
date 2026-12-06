# Max-flow task scheduling

Finds the cheapest team of researchers that can staff a set of scheduled
tasks, and optionally prints who works on what. Whether a given team can do
the job is decided with a maximum flow computed by the Ford-Fulkerson
algorithm.

## The problem

- Researchers belong to departments. Each has a cost, a limit of hours in
  total and a limit of hours per day.
- A team takes the first `k` researchers of each department, in the order
  they are listed (`k` may be zero).
- A task takes place on a given day and hour and needs between `min` and
  `max` people. Each person on a task works one hour.
- Tasks form groups. A group needs an exact number of person-hours in total.
- Nobody works on two tasks in the same hour.

The program prints the cost of the cheapest team that can staff every task,
or `NO` when no team can.

## How it works

Teams are tried from the cheapest to the most expensive. For each team a flow
network is built:

```
source -> researcher -> day -> hour -> task -> sink
                                          \-> group -> sink
```

| Edge | Capacity |
|---|---|
| source → researcher | the researcher's total hours |
| researcher → day | the researcher's daily hours |
| day → hour | 1, so nobody does two tasks at once |
| hour → task | 1, for every task in that day and hour |
| task → sink | `min` people of the task |
| task → group | `max - min` people of the task |
| group → sink | hours of the group minus the sum of `min` of its tasks |

The team can staff all tasks exactly when the maximum flow equals the sum of
the hours of all groups. The flow on the hour → task edges is the schedule.

The maximum flow is found with Ford-Fulkerson: a depth-first search looks for
an augmenting path in the residual network and pushes flow along it, until no
path is left.

The number of teams is the product of (department size + 1), so the search is
meant for a small number of departments.

## Build

Requires CMake 3.16+ and a C++17 compiler.

```sh
cmake -S . -B build
cmake --build build
```

## Test

```sh
ctest --test-dir build --output-on-failure
```

Each test pipes `tests/<name>.in` into the program and compares the output
with `tests/<name>.expected`.

## Input format

Whitespace-separated values on standard input. Names must not contain spaces.

```
mode                              1 = summary, 2 = summary with schedule
D                                 number of departments
  D times:
    name R                        department name, number of researchers
    R times:
      name cost total daily       researcher: cost, total hours, daily hours
G                                 number of task groups
  G times:
    name T hours                  group name, number of tasks, person-hours
    T times:
      day hour min max            task: when it happens, how many people
```

## Output

The cost of the team, then one line per department that contributes at least
one researcher: its name and how many of its researchers are in the team.

In mode 2 each department line is followed by its researchers: name and hours
worked, then one line `group day hour` per task assigned to that researcher.

When no team can staff the tasks the output is `NO`.

## Example

```
2
2
Physics 2
Ada 5 2 2
Bob 9 2 2
Biology 1
Cleo 3 2 2
1
Sampling 2 3
1 8 1 2
1 9 1 2
```

Output:

```
8
Physics 1
Ada 2
Sampling 1 8
Sampling 1 9
Biology 1
Cleo 1
Sampling 1 8
```

The group needs three person-hours. Ada alone can give two, so the cheapest
team adds Cleo, who costs less than Bob.
