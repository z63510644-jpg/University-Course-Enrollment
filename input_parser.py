"""Read the input file described in section 6.1 of the brief.

    C S                              courses, students
    P                                how many prerequisite lines follow
    <u v> ...                        u must be completed before v
    CS                               how many section lines follow
    <SecID CID Capacity Start End> ...
    <SID Level GPA MaxCredits K c1 ... cK> ...   one line per student
    M                                how many event lines follow
    <event lines> ...
"""

from events import CloseEvent, DropEvent, EnrollEvent, OpenEvent, SwapEvent
from simulator import Simulator


def read_input(path):
    """Build a Simulator from the file and return it, ready to run."""
    lines = []
    with open(path, "r", encoding="utf-8") as handle:
        for raw in handle:
            line = raw.split("#", 1)[0].strip()     # '#' starts a comment
            if line:
                lines.append(line)

    reader = _LineReader(lines)

    simulator = Simulator()
    header = reader.next().split()
    # The header is "C S". Only S is needed here: every course is described by
    # the prerequisite lines, the section lines and the students' completed
    # courses, so the course count adds nothing to the parse.
    student_count = int(header[1])

    for _ in range(reader.next_int()):
        before, after = reader.next().split()
        simulator.add_prerequisite(before, after)

    for _ in range(reader.next_int()):
        parts = reader.next().split()
        simulator.add_section(parts[0], parts[1], int(parts[2]), int(parts[3]), int(parts[4]))

    for _ in range(student_count):
        parts = reader.next().split()
        completed_count = int(parts[4])
        simulator.add_student(parts[0], parts[1], float(parts[2]), int(parts[3]),
                              parts[5:5 + completed_count])

    for _ in range(reader.next_int()):
        simulator.schedule(_read_event(reader.next()))

    return simulator


class _LineReader:
    """Hands out the file line by line, so the parsing above reads top to bottom."""

    def __init__(self, lines):
        self.lines = lines
        self.position = 0

    def next(self):
        if self.position >= len(self.lines):
            raise ValueError("the input file ended early")
        line = self.lines[self.position]
        self.position += 1
        return line

    def next_int(self):
        return int(self.next())


def _read_event(line):
    parts = line.split()
    code = parts[0]
    if code == "E":
        return EnrollEvent(int(parts[1]), parts[2], parts[3])
    if code == "D":
        return DropEvent(int(parts[1]), parts[2], parts[3])
    if code == "O":
        return OpenEvent(int(parts[1]), parts[2], parts[3], int(parts[4]), int(parts[5]), int(parts[6]))
    if code == "X":
        return CloseEvent(int(parts[1]), parts[2])
    if code == "S":
        return SwapEvent(int(parts[1]), parts[2], parts[3], parts[4])
    raise ValueError("unknown event code: {}".format(code))
