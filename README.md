# University Course Enrollment System

Data Structures and Algorithms course project: a discrete-event simulation of a
university enrollment system, written in C++17.

Students ask for sections. The system checks their prerequisites, their
timetable, their credit limit and the seats left, then seats them, waitlists
them or rejects them. A seat that frees up goes to the best waiting student at
the same timestep. A section swap either happens completely or not at all.

Only the standard library is used: nothing to download or install except a
compiler.

## Step 1: get a compiler (Windows)

If you already have `g++`, skip to step 2 and check it with `g++ --version`.

If you do not, install MinGW-w64 g++ with MSYS2:

1. Install MSYS2 from https://www.msys2.org (the installer is on that page).
   In a terminal you can also run: `winget install -e --id MSYS2.MSYS2`
2. Open **MSYS2 UCRT64** from the Start menu and run:

       pacman -S --needed base-devel mingw-w64-ucrt-x86_64-gcc

3. Add the compiler to your PATH: open Start, search "environment variables",
   choose *Edit the system environment variables* > *Environment Variables*, pick
   `Path`, then *Edit* > *New*, and add:

       C:\msys64\ucrt64\bin

4. Close every terminal, open a new one, and check:

       g++ --version

No installer wanted? Download the WinLibs build from https://winlibs.com, unzip
it, and add its `bin` folder to PATH the same way.

## Step 2: build it

From this folder:

    g++ -std=c++17 -O2 -o enrollment main.cpp

On Windows the compiler writes `enrollment.exe`. There is also a Makefile, so
`make` does the same thing if you have `make` installed.

## Step 3: run it

Silent mode: runs the whole simulation and writes the audit log plus the summary
to `output.txt`.

    ./enrollment sample_input.txt

Interactive mode: shows one snapshot per timestep and waits for you to press
Enter before moving to the next one.

    ./enrollment sample_input.txt --interactive

On Windows use `.\enrollment.exe` instead of `./enrollment`.

In VS Code: open this folder, install the Microsoft **C/C++** extension if you
want syntax help, then Terminal > New Terminal and run the two commands from
steps 2 and 3. `.\enrollment.exe --help` lists the options.

## What the sample input produces

`sample_input.txt` is the sample from the project description. The log:

    1 Enroll S103 SEC1 OK
    2 Enroll S102 SEC1 Waitlisted
    3 Enroll S101 SEC3 OK
    5 Drop S103 SEC1 OK
    5 Promote S102 SEC1 OK
    6 Swap S101 SEC3->SEC2 OK

Read it in order:

1. Timestep 1: S103 (Freshman, completed CS101) asks for SEC1, a CS201 section
   with one seat. Prerequisite fine, no clash, credits fine, seat free: seated.
2. Timestep 2: S102 asks for the same section. Prerequisite fine, but the one
   seat is taken, so S102 joins the waitlist.
3. Timestep 3: S101 (Senior, completed CS101 and CS201) asks for SEC3, a CS301
   section. Seated.
4. Timestep 5: S103 drops SEC1. The seat is free, so the waitlist moves up at the
   same timestep and S102 is promoted.
5. Timestep 6: S101 swaps from SEC3 to SEC2. The destination is checked with
   SEC3 already released, so nothing clashes, and both moves happen together.

Then the summary:

    === SUMMARY ===
    Enroll requests: 3  (OK 2, Waitlisted 1, Rejected 0)
    Waitlist: 1 promotion(s), average time-to-enroll 3.0 timesteps
    Section utilization:
      SEC1 CS201: 1/1 (100.0%)
      SEC2 CS201: 1/2 (50.0%)
      SEC3 CS301: 0/2 (0.0%)
    Acceptance rate by student level (accepted at request time):
      Senior: 1 request(s), 1 accepted (100.0%)
      Junior: 1 request(s), 0 accepted (0.0%)
      Freshman: 1 request(s), 1 accepted (100.0%)
    Conflicts prevented: time 0, prerequisite 0, credits 0, duplicate 0
    Swaps: 1 request(s), 1 completed

`demo_open_close.txt` is a second input that exercises the other two event types
(opening and closing a section) and a swap that is refused:

    ./enrollment demo_open_close.txt

## The files

    main.cpp            the input file reader, the summary, the console, main()
    simulator.hpp       the clock, the rules, the statistics, the five events
    models.hpp          Student, Course, Section, WaitlistEntry
    data_structures.hpp the hand-written heap, prerequisite graph, interval set
    sample_input.txt    the sample from the project description
    demo_open_close.txt a second input that opens and closes a section
    Makefile            optional; the g++ line above is enough

## The requirements, and where each one is

| What the project asks for | Where it is |
| --- | --- |
| Discrete-event engine: a clock that advances timestep by timestep | `simulator.hpp`, `Simulator::runStep()` and `Simulator::run()` |
| Read the input file format of section 6.1 | `main.cpp`, `readInput()` |
| The five event codes E, D, O, X, S | `simulator.hpp` (one class each), `main.cpp` `readEvent()` |
| Prerequisite check | `data_structures.hpp` `PrerequisiteGraph`, used in `Simulator::check()` |
| Timetable clash check | `data_structures.hpp` `IntervalSet::overlaps()`, used in `Simulator::check()` |
| Credit limit check | `models.hpp` `Student::credits()`, used in `Simulator::check()` |
| Seat capacity | `models.hpp` `Section::isFull()`, used in `Simulator::enroll()` |
| Waitlist priority: level, then arrival, then GPA | `models.hpp` `WaitlistKey`, `Section::addToWaitlist()` |
| Waitlist as a priority queue | `data_structures.hpp` `PriorityQueue`, a hand-written binary heap |
| Automatic promotion when a seat frees up | `Simulator::promoteFrom()` |
| Atomic swap, all or nothing | `Simulator::swap()` |
| Opening and closing sections | `Simulator::openSection()`, `Simulator::closeSection()` |
| Audit log, `TS Action SID SecID Result [Reason]` | `Simulator::record()` |
| Aggregate statistics | `main.cpp`, `summaryLines()` |
| Interactive mode snapshots | `main.cpp`, `showSnapshot()` and `runInteractive()` |
| Silent mode | `Simulator::run()`; `main()` writes the file |
| Suggested classes (Simulator, Student, Course, Section, Event, UI) | `simulator.hpp`, `models.hpp`, `main.cpp` |
| No global variables, no copying of entities | every rule is a method on `Simulator`; students and sections are passed by reference |
| Deterministic tie-breaking | `PriorityQueue` returns equal keys in the order they were pushed |

## The five events

    E TS SID SecID                          a student asks for a seat
    D TS SID SecID                          a student gives a seat back
    O TS SecID CID Capacity Start End       a new section is offered
    X TS SecID                              a section is cancelled
    S TS SID SecID_from SecID_to            an atomic move to another section

A timestep only exists when an event happens at it, so the clock jumps from 3 to
5 in the sample.

## The data structures, and why they are hand-written

The course grades the data structures, so three of them are written out rather
than taken from the library:

- **`PriorityQueue`** is a binary min-heap on a `std::vector`: `siftUp` and
  `siftDown`, plus a push counter so two equal keys keep their arrival order. It
  runs the event queue and every waitlist.
- **`PrerequisiteGraph`** is a directed graph held as adjacency lists in both
  directions: forward for what a course unlocks, backward for the question the
  check actually asks, "what does this course need first".
- **`IntervalSet`** keeps a student's timetable as intervals sorted by start, and
  finds a clash with a hand-written binary search, so the check is logarithmic in
  the number of sections taken.

The rosters and the completed-course lists are `std::unordered_set`, which is a
hash set: the brief asks for a hash set there, and the standard one is the honest
way to get it.

## Assumptions worth knowing before the discussion

- **Credit hours.** The input format never states how many credits a course is
  worth, so every course is worth `COURSE_CREDITS = 3`, one constant at the top
  of `models.hpp`. Change that number if the doctor says otherwise.
- **Order of the checks.** Prerequisites, then timetable, then credit limit, as
  the project description fixes. Two sections of the same course are rejected as
  `Duplicate` after those three, and seat capacity is checked last.
- **A swap is all or nothing.** If the destination is full or the student would
  clash, the swap is rejected and the student keeps the section they had. There
  is no waitlist for a swap.
- **Opening a section** gives its new seats to students already waiting for that
  course, because they were waiting for the course, not for one room.
- **Closing a section** drops everyone enrolled (`SectionClosed`) and clears its
  waitlist (`Cancel ... SectionClosed`).
- **A promotion can skip a candidate** who no longer fits, for example because
  they took another course in the meantime. That candidate is logged as
  `Promote ... Rejected <reason>` and the next one gets the seat.
- **Fairness numbers** count a request as accepted when it was accepted at
  request time, which is how the project description defines acceptance. A
  student who was waitlisted and later promoted therefore appears as `Waitlisted`
  in the breakdown and in the promotion line, not as an acceptance.
