"""University Course Enrollment System - a discrete-event simulation.

Run it:

    python main.py sample_input.txt                silent mode, writes output.txt
    python main.py sample_input.txt --interactive   step timestep by timestep
"""

import argparse

from input_parser import read_input
from ui import UI, summary_lines


def main():
    parser = argparse.ArgumentParser(
        description="University Course Enrollment System (discrete-event simulation)")
    parser.add_argument("input_file", help="input file to simulate, for example sample_input.txt")
    parser.add_argument("--interactive", action="store_true",
                        help="show a snapshot of every timestep and wait for Enter")
    parser.add_argument("--output", default="output.txt",
                        help="where to write the audit log and the summary (default: output.txt)")
    args = parser.parse_args()

    simulator = read_input(args.input_file)

    if args.interactive:
        UI(simulator).run()
    else:
        simulator.run()

    lines = list(simulator.log_lines) + [""] + summary_lines(simulator)
    with open(args.output, "w", encoding="utf-8") as handle:
        handle.write("\n".join(lines) + "\n")

    print("\n".join(summary_lines(simulator)))
    print("")
    print("Full log written to {}".format(args.output))


if __name__ == "__main__":
    main()
