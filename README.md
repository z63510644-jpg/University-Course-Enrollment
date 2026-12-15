# University Course Enrollment System

Data Structures and Algorithms course project: a discrete-event simulation of a
university enrollment system.

Students ask for sections. The system checks their prerequisites, their
timetable, their credit limit and the seats left, then seats them, waitlists
them or rejects them. A seat that frees up goes to the best waiting student at
the same timestep. A section swap either happens completely or not at all.

Written in plain Python, no packages to install.

## Run it

Silent mode: runs the whole simulation and writes the audit log plus the summary
to `output.txt`.

    python main.py sample_input.txt

Interactive mode: shows one snapshot per timestep and waits for you to press
Enter before moving to the next one.

    python main.py sample_input.txt --interactive

In VS Code: open this folder, then Terminal > New Terminal, and run either
command above. `python main.py --help` lists the options.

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

    python main.py demo_open_close.txt

## The requirements, and where each one is

| What the project asks for | Where it is |
| --- | --- |
| Discrete-event engine: a clock that advances timestep by timestep | `simulator.py`, `Simulator.run_step()` and `Simulator.run()` |
| Read the input file format of section 6.1 | `input_parser.py`, `read_input()` |
| The five event codes E, D, O, X, S | `events.py` (one class each), `input_parser._read_event()` |
| Prerequisite check | `data_structures.py` `PrerequisiteGraph`, used in `simulator._check()` |
| Timetable clash check | `data_structures.py` `IntervalSet.overlaps()`, used in `simulator._check()` |
| Credit limit check | `models.py` `Student.credits()`, used in `simulator._check()` |
| Seat capacity | `models.py` `Section.is_full()`, used in `simulator.enroll()` |
| Waitlist priority: level, then arrival, then GPA | `models.py` `WaitlistEntry.priority_key()`, `Section.add_to_waitlist()` |
| Waitlist as a priority queue | `data_structures.py` `PriorityQueue`, a hand-written binary heap |
| Automatic promotion when a seat frees up | `simulator._promote_from()` |
| Atomic swap, all or nothing | `simulator.swap()` |
| Opening and closing sections | `simulator.open_section()`, `simulator.close_section()` |
| Audit log, `TS Action SID SecID Result [Reason]` | `simulator.record()` |
| Aggregate statistics | `ui.py`, `summary_lines()` |
| Interactive mode snapshots | `ui.py`, `UI.show()` |
| Silent mode | `Simulator.run()`; `main.py` writes the file |
| Suggested classes (Simulator, Student, Course, Section, Event, UI) | one class each, in `simulator.py`, `models.py`, `events.py`, `ui.py` |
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

## The files

    main.py             command line: silent or interactive
    input_parser.py     reads the input file
    simulator.py        the clock, the rules, the statistics
    models.py           Student, Course, Section, WaitlistEntry
    events.py           Event and the five event types
    ui.py               the interactive snapshots and the summary
    data_structures.py  prerequisite graph, interval set, priority queue
    sample_input.txt    the sample from the project description
    demo_open_close.txt a second input that opens and closes a section

## Assumptions worth knowing before the discussion

- **Credit hours.** The input format never states how many credits a course is
  worth, so every course is worth `COURSE_CREDITS = 3`, one constant at the top
  of `models.py`. Change that number if the doctor says otherwise.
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
