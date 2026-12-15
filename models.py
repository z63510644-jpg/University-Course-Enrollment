"""The entities of the enrollment system: Student, Course, Section."""

from data_structures import IntervalSet, PriorityQueue

# The input file never states credit hours per course, so every course is worth
# the same number of credits. Change this one number if the doctor says
# otherwise; nothing else in the code has to change.
COURSE_CREDITS = 3

# Senior is the strongest waitlist tier, Freshman the weakest.
LEVEL_RANK = {"Freshman": 1, "Sophomore": 2, "Junior": 3, "Senior": 4}


class Student:
    """One student: who they are, what they passed, and what they are taking."""

    def __init__(self, sid, level, gpa, max_credits, completed):
        self.sid = sid
        self.level = level
        self.gpa = gpa
        self.max_credits = max_credits
        self.completed = set(completed)     # hash set of course ids already passed
        self.enrolled = {}                  # section id -> (start, end)
        self.schedule = IntervalSet()       # the time intervals of those sections

    def credits(self):
        return len(self.enrolled) * COURSE_CREDITS

    def has_time_conflict(self, start, end):
        return self.schedule.overlaps(start, end)

    def is_enrolled_in(self, sec_id):
        return sec_id in self.enrolled

    def enroll(self, sec_id, start, end):
        self.enrolled[sec_id] = (start, end)
        self.schedule.add(start, end)

    def drop(self, sec_id):
        start, end = self.enrolled.pop(sec_id)
        self.schedule.remove(start, end)


class Course:
    """One course: its credit weight and the sections offered for it."""

    def __init__(self, cid):
        self.cid = cid
        self.credits = COURSE_CREDITS
        self.sections = []


class WaitlistEntry:
    """One student waiting for one section.

    The heap key is (level rank, arrival time, GPA) in the direction the brief
    asks for: Senior first, then the earlier request, then the higher GPA.
    Rank and GPA are negated because a min-heap pops the smallest key.
    """

    def __init__(self, sid, level, gpa, request_ts):
        self.sid = sid
        self.level = level
        self.gpa = gpa
        self.request_ts = request_ts

    def priority_key(self):
        return (-LEVEL_RANK[self.level], self.request_ts, -self.gpa)


class Section:
    """One section: seats, a time slot, a roster and a priority waitlist."""

    def __init__(self, sec_id, course_id, capacity, start, end):
        self.sec_id = sec_id
        self.course_id = course_id
        self.capacity = capacity
        self.start = start
        self.end = end
        self.roster = set()          # hash set of enrolled student ids
        self.waitlist = PriorityQueue()
        self.waiting = {}            # student id -> WaitlistEntry
        self.is_open = True

    def is_full(self):
        return len(self.roster) >= self.capacity

    def add_to_waitlist(self, entry):
        self.waitlist.push(entry.priority_key(), entry)
        self.waiting[entry.sid] = entry

    def waitlist_head(self):
        return self.waitlist.peek()

    def clear_waitlist(self):
        self.waitlist = PriorityQueue()
        self.waiting = {}
