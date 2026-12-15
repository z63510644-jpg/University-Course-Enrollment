"""The three data structures this project is graded on.

They are written by hand and kept small enough to read line by line:

    PrerequisiteGraph   directed graph of course prerequisites (adjacency lists)
    IntervalSet         sorted set of time intervals, for timetable clashes
    PriorityQueue       binary min-heap, used for the event queue and waitlists
"""

import bisect


class PrerequisiteGraph:
    """A directed graph of courses.

    add_edge("CS101", "CS201") means CS101 must be completed before CS201.
    The edges are kept in both directions: `next_courses` is the adjacency list
    (what a course unlocks) and `required_before` answers "what does this course
    need first", which is the question the enrollment check asks.
    """

    def __init__(self):
        self.next_courses = {}      # course id -> courses that need it first
        self.required_before = {}   # course id -> set of courses it needs first

    def add_edge(self, before, after):
        self.next_courses.setdefault(before, [])
        self.next_courses.setdefault(after, [])
        self.required_before.setdefault(before, set())
        self.required_before.setdefault(after, set())
        if after not in self.next_courses[before]:
            self.next_courses[before].append(after)
        self.required_before[after].add(before)

    def prerequisites_of(self, course_id):
        return self.required_before.get(course_id, set())

    def is_satisfied(self, course_id, completed):
        """True when every prerequisite of the course is already completed."""
        return self.prerequisites_of(course_id).issubset(completed)


class IntervalSet:
    """A sorted set of half-open time intervals [start, end).

    The intervals are kept sorted by start time, so a timetable clash is a
    binary search instead of a walk over every enrolled section.
    """

    def __init__(self):
        self.intervals = []

    def overlaps(self, start, end):
        position = bisect.bisect_left(self.intervals, (start, float("-inf")))
        # The first interval that starts at or after `start`.
        if position < len(self.intervals) and self.intervals[position][0] < end:
            return True
        # The interval just before it can still run into ours.
        if position > 0 and self.intervals[position - 1][1] > start:
            return True
        return False

    def add(self, start, end):
        bisect.insort(self.intervals, (start, end))

    def remove(self, start, end):
        self.intervals.remove((start, end))

    def __len__(self):
        return len(self.intervals)


class PriorityQueue:
    """A binary min-heap: push a key with an item, pop the smallest key first.

    Equal keys come back in the order they were pushed. That is what keeps the
    event queue in file order inside one timestep, and the waitlist first in
    first out inside one academic level.
    """

    def __init__(self):
        self.heap = []      # entries of (key, push order, item)
        self.pushes = 0

    def push(self, key, item):
        self.pushes += 1
        self.heap.append((key, self.pushes, item))
        self._sift_up(len(self.heap) - 1)

    def pop(self):
        if not self.heap:
            raise IndexError("pop from an empty PriorityQueue")
        top = self.heap[0]
        last = self.heap.pop()
        if self.heap:
            self.heap[0] = last
            self._sift_down(0)
        return top[2]

    def peek(self):
        return self.heap[0][2] if self.heap else None

    def is_empty(self):
        return not self.heap

    def __len__(self):
        return len(self.heap)

    def sorted_items(self):
        """Every item in priority order. Used for the console snapshots."""
        return [entry[2] for entry in sorted(self.heap)]

    def _sift_up(self, index):
        while index > 0:
            parent = (index - 1) // 2
            if self.heap[parent][:2] <= self.heap[index][:2]:
                break
            self.heap[parent], self.heap[index] = self.heap[index], self.heap[parent]
            index = parent

    def _sift_down(self, index):
        size = len(self.heap)
        while True:
            left = 2 * index + 1
            right = left + 1
            smallest = index
            if left < size and self.heap[left][:2] < self.heap[smallest][:2]:
                smallest = left
            if right < size and self.heap[right][:2] < self.heap[smallest][:2]:
                smallest = right
            if smallest == index:
                return
            self.heap[index], self.heap[smallest] = self.heap[smallest], self.heap[index]
            index = smallest
