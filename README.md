# Spike OS Simulator

Educational operating-system simulator written in C (For Mac).

## Features

- Interactive command shell and parser
- Kernel boot/shutdown lifecycle
- Process Control Blocks and process table
- FCFS, Round Robin, and Priority scheduling
- Simulated memory allocation/deallocation
- Simulated disk and filesystem
- IPC message queues
- Mutexes and counting semaphores using pthread mutex/condition variables
- Deadlock detection and basic recovery
- Live dashboard snapshot
- Thread-safe event logger
- Centralized error/utilities layer

## Build

Requirements: C11 compiler and POSIX threads.

```bash
make
```

## Run

```bash
make run
```

Or:

```bash
./spike
```

Run the executable from the project root so the `data/` paths resolve correctly.

## Useful commands

```text
help
ls
mkdir test
touch test.txt
write test.txt "hello world"
cat test.txt
create p1 5 10
ps
schedule rr
run
meminfo
malloc 64
memmap
queue create main
send 1 1 2 hello
receive 1
mutex create 1 m1
mutex lock 1 1
mutex unlock 1 1
semaphore create 1 sem1 2
semaphore wait 1
semaphore signal 1
deadlock
dashboard
exit
```

## Project layout

```text
Spike/
├── include/   Public module interfaces
├── src/       C implementations
├── data/      Runtime/configuration data files
├── Makefile
└── README.md
```

## Notes

This is a simulator, not a bootable kernel. pthreads are used only to safely model concurrent subsystem behavior.

## Runtime fix applied

The memory map deadlock was fixed in `src/memory.c`.

`memory_print_map()` holds `manager->lock` while printing the map. It previously called
`memory_fragmentation()`, which attempted to acquire the same non-recursive mutex again.
The fragmentation calculation is now performed inline while the lock is already held.

Build and run:

```bash
make clean
make
./spike
```
