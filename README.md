# Dulciana OS

A multi-process operating system simulator for Ubuntu, written in C++17 and Qt 5. It boots to a desktop with 16 applications. Behind every window is a process that the simulated kernel schedules, blocks and ends.

![Dulciana OS on Ubuntu 24.04 with the Snake Game and the live Gantt chart of the scheduler](docs/images/desktop.jpg)

Every simulated process also has a real Linux process behind it. The kernel creates it with `fork()` and `execv()`, stops it with `SIGSTOP` when it loses the CPU, and continues it with `SIGCONT` when it gets the CPU back.

## Run it

```bash
git clone https://github.com/Wabil-Rehman/Dulciana-OS.git
cd Dulciana-OS
./build.sh --run
```

The script builds the project and starts it. If packages are missing, it installs them first and asks for your password.

| Command | What it does |
|---|---|
| `./build.sh` | Builds, then asks whether to run |
| `./build.sh --run` | Builds and runs |
| `./build.sh --test` | Builds and runs all tests |

Tested on Ubuntu 24.04. It needs Qt 5.15, which Ubuntu 22.04 has as well, but it has not been tested there.

<details>
<summary>Build by hand</summary>

```bash
sudo apt-get install build-essential cmake qtbase5-dev fonts-noto-color-emoji
cmake -S . -B build && cmake --build build -j$(nproc)
./build/DulcianaOS
```

</details>

## What it demonstrates

| Concept | In Dulciana OS |
|---|---|
| Processes | Process control blocks with CPU registers, five states, `fork()`, `exec()` and `wait()` |
| CPU scheduling | Multi-level feedback queue with aging on two cores, with a live Gantt chart |
| Memory management | 1024 KB in 16 fixed partitions, first fit, internal fragmentation, out-of-memory rejection |
| Synchronization | Two mutexes and a counting semaphore that really block processes |
| Deadlocks | Resource allocation graph, cycle detection, recovery by ending one process |
| Interrupts and system calls | Timer, I/O, exit, kill, minimize, restore and system call |
| Devices | Disk, Display and Audio, each with a waiting queue |

## Screenshots

| Scheduling: four CPU-bound processes share two cores | Deadlock: two processes wait for each other's lock |
|---|---|
| ![Gantt chart of two CPU cores](docs/images/gantt.jpg) | ![Red circle of arrows between two processes and two locks](docs/images/deadlock.jpg) |

| Memory: the hatched part of a partition is wasted | Processes: state, queue and what each one waits for |
|---|---|
| ![Map of the 16 memory partitions](docs/images/memory.jpg) | ![Task Manager with waiting, ready and running processes](docs/images/processes.jpg) |

![ps in an Ubuntu terminal lists the Linux process of every application](docs/images/linux.jpg)

**Linux processes.** `ps` shows the same PIDs as the Task Manager. `S` has the CPU, `T` was stopped by the scheduler of Dulciana OS.

## Things to try

| What | How | What you see |
|---|---|---|
| Time sharing | Play Snake, then start four CPU-bound processes in Kernel Lab | The snake slows down, because it moves only while its process has a core |
| Time quantum | Move the slider in Kernel Lab and watch the Gantt chart in System Monitor | Longer or shorter turns on the CPU |
| Deadlock | Kernel Lab → Create a deadlock | A red circle of arrows. After a few seconds one process is ended and the other one finishes |
| Semaphore | Kernel Lab → Fill the semaphore | Three workers enter, two wait |
| Child processes | Copy a file and watch Task Manager | A child `copy-worker` appears and its parent waits for it |
| Out of memory | Start 256 KB processes in Kernel Lab | The memory map fills up, then the launch is rejected |
| Kill from Linux | `kill -9 <Linux PID>` in a terminal, with the PID from Task Manager | The application closes in Dulciana OS too |

## How it works

![Layers: applications, Qt GUI, kernel, Linux](docs/images/architecture.png)

The kernel is a library of its own that links only QtCore, so it cannot depend on windows. One timer drives everything: a **tick** is 100 ms.

**Processes.** Every process runs a small program made of instructions such as `CPU`, `LOCK`, `IO`, `FORK_EXEC` and `EXIT`. Its registers are saved and restored on every context switch.

**Scheduler.** Q1 is for system processes, Q2 for normal applications, Q3 for background and CPU-bound processes.
- No process keeps a core longer than the time quantum, 300 ms by default.
- A process that uses its whole quantum moves one queue down. One that blocks earlier returns to its own queue.
- After 2 seconds of waiting in Q2 or Q3, aging moves a process one queue up, so nobody starves.

**Memory.** A process always gets whole partitions of 64 KB. Large processes need several free partitions in a row.

**Locks and deadlocks.** A process that has to wait for a mutex or semaphore goes to `WAITING`. Once per second the detector looks at processes that have waited for a mutex for 3 seconds or longer. If they form a cycle, it ends the youngest one and its locks go to the others.

**Files.** The simulated disk is the folder `~/DulcianaDisk`. The file applications create, change and delete files only there. Each job runs in a child process that locks the file system and waits for the disk.

**Linux processes.** Each simulated process starts one `dulciana-worker`. `READY` and `WAITING` mean `SIGSTOP`, `RUNNING` means `SIGCONT`, `TERMINATED` means `SIGKILL` and `waitpid()`.

## Applications

| App | Description | Queue | Memory |
|---|---|---|---|
| 🔢 Calculator | +, −, ×, ÷, %, ± with mouse or keyboard | Q2 | 32 KB |
| 📝 Notepad | Saves by itself within 5 seconds and restores unsaved text | Q2 | 48 KB |
| 🕐 Clock | Analog and digital clock with date | Q2 | 16 KB |
| 📄 File Creator | Creates text files, asks before replacing one | Q2 | 32 KB |
| 🗑️ File Deleter | Deletes files after a question | Q2 | 32 KB |
| ℹ️ File Info | Size, dates, owner and permissions | Q2 | 16 KB |
| 📋 Copy File | Copies files and shows the progress | Q2 | 32 KB |
| 📦 Move File | Moves and renames files | Q2 | 32 KB |
| 🐍 Snake Game | Arrow keys or WASD, one move per CPU tick | Q2 | 64 KB |
| 🎵 Music Player | Simulated playback on the shared Audio device | Q3 | 48 KB |
| ⏰ Alarm | Any number of alarms, rings as a desktop message | Q2 | 16 KB |
| 📊 System Monitor | CPU usage, Gantt chart, memory map, locks and system log | Q1 | 32 KB |
| 📃 Text Editor | Bold, italic, underline and font sizes, saved as HTML | Q2 | 64 KB |
| 🎲 Random Generator | Random numbers in any range | Q2 | 16 KB |
| ⚙️ Task Manager | All processes with their Linux PIDs, can end them | Q1 | 32 KB |
| 🧪 Kernel Lab | Experiments with CPU load, deadlock, semaphore, memory and time quantum | Q1 | 32 KB |

## Tests

`./build.sh --test` builds and runs 65 tests:

- `tests/kernel_tests.cpp`: 30 tests of the scheduler, process states, memory, locks, deadlocks, `fork`/`exec`/`wait` and the Linux processes
- `tests/gui_tests.cpp`: 35 tests that click and type in the application windows, without needing a screen

`./build/measurements` prints CPU shares, the effect of the time quantum, and memory use.

## Limitations

- The simulator draws all windows itself. The Linux process behind an application only controls when its background work moves on, such as the snake, the clock, auto-save and alarms. Clicks and keys are handled by Qt directly.
- Memory is only counted. Processes do not read or write the simulated RAM.
- The Music Player makes no sound.
- A tick of 100 ms is far longer than on a real system, so that you can watch the scheduler.

## Project structure

```
Dulciana-OS/
├── build.sh, CMakeLists.txt, main.cpp
├── kernel/   scheduler, processes, memory, locks, devices, Linux workers
├── gui/      boot screen, desktop, windows, taskbar, charts, theme
├── apps/     OsApp base class and the 16 applications
├── tests/    kernel_tests, gui_tests, measurements
└── docs/     pictures for this page
```

## Team

Made for the Operating Systems Lab (CL-2006) by

- **Wabil Rehman**: GUI design and application development
- **Haroon Noor**: process creation and scheduling
- **Moiz Tariq**: kernel design, memory and resource management
