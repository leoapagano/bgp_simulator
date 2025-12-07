# BGP Simulator
This is a simple C++ based BGP simulator I wrote for my CSE 3150 Course Project.

## Table of Contents
- [Usage](#usage)
- [Testing](#testing)
- [Performance](#performance)
- [The Development Process](#the-development-process)
- [IMPORTANT DISCLAIMER](#important-disclaimer)

---

### Usage
Build and run the simulator. The program requires you to supply relationships and announcements via files. You must provide `--relationships <file>` and `--announcements <file>`.

Examples:

```shell
make
./bgp_simulator --relationships rel.txt --announcements anns.csv
```

With optional ROV ASNs and custom output path:

```shell
make
./bgp_simulator --relationships rel.txt --announcements anns.csv --rov-asns rov_asns.csv --output ribs.csv
```

File formats:

- Relationships file: plain text where each line is `int|int|int|string` (example: `1|11537|0|bgp`).
- Announcements CSV: header optional, rows like `seed_asn,prefix,rov_invalid` (example: `1,10.0.0.0/24,False`).
- ROV ASNs: optional CSV with one ASN per line (example: `174`).

The output RIB CSV defaults to `ribs.csv` when `--output` is not specified.

### Testing
To get started, install pytest dependencies:

```shell
python3 -m venv ./venv
source venv/bin/activate
pip install -r requirements.txt
```

Then, simply run `make test` (or `pytest` if you already compiled).

### Performance
This codebase is single-threaded. Meaning, it will only run on one core, but it will max out that core for a few seconds.

From my testing with the `prefix` test case, it ran in 0.8 seconds wall clock time - that's 0.77 seconds of user time and 0.02 seconds of system time - and used a maximum of about 100 megabytes of RAM for a very short period of time.

From my testing with the `many` test case (not included in this repo due to it containing files over 100 MB), it ran in 6.91 seconds wall clock time - that's 6.42 seconds of user time and 0.45 seconds of system time - and used a maximum of about 1800 megabytes of RAM for a very short period of time.

You may reproduce these results yourself by prefixing `gtime -v` to your `./bgp_simulator ...` command.

Please note that adding the `--verbose` flag significantly slows down the program's execution speed. This is not only because of the time it takes to print text to the terminal, but also because not using the `--verbose` flag eliminates the need to determine "what" to print in the first place (usually by calling a `to_string()` method on some object).

### The Development Process
Prior to the gut job (commits `b8cd20148d91718b4d3190f1f9c040444ef6f44b` through `94fcbfe7a9f36f2bdfeeda9245743e93aa91479a`), most of `main.cpp` was written by me, and most of the rest of the codebase (excluding headers) was very poorly written by GPT-5 mini. Of course, I now know that GPT-5 mini is an awful language model for programming tasks of this caliber because it made several mistakes, including but not limited to:

- it used `new` without later using `delete` (seriously how do you even make this mistake they drill it into your head to NOT DO THIS the day you learn manual memory management)
- it stored the `BGP` object (having since been removed from the codebase and refactored into `ASNetwork`) as a pointer within every single `AS` object, a pointer which the parent `ASNetwork` dereferenced without null-pointer checking first
- instead of using an `unordered_map` directly like the codebase does now, it used an `unordered_map` to map ASNs to indices in another `vector` object - this caused a significant performance hit because it completely throws away the performance advantages of using an `unordered_map` over a `vector` in this case (O(1) insertion and search performance rather than O(n))
- it took nearly 10 full minutes of a maxed out CPU core to run a particular test case, whereas my mostly by-hand reimplementation ran the same test case in 6 seconds (see: Performance)

After I threw out all of this garbage code, I reimplemented the rest of the codebase entirely by hand (barring `ASNetwork::propagate()` and `ASNetwork::flatten()`, which were partly but not wholly written by Claude Opus 4.5) to much better end results. All in all, it took me about 8 hours worth of work to finish reimplementing this project post-gut job.

The only major difference between the codebase as described in the PDF and my codebase, was the aforementioned lack of a BGP object. I decided to simply let the AS Network class handle all of the business logic for propagation and whatnot. Otherwise, I implemented it the exact same way as was described in the PDF.

### IMPORTANT DISCLAIMER
The reason for this repository being published is so that it may serve as a) personal reference, and b) proof that I understand the concepts taught in the course. <u>As such, I do not condone plagarism or academic misconduct in any way</u>. Do not clone, reproduce, or steal the code in this repository, as that is plagarism.

> Per the University of Connecticut's [academic integrity policy](https://community.uconn.edu/the-student-code/the-student-code-appendix-a/), "Academic misconduct is dishonest or unethical academic behavior that includes, but is not limited to, misrepresenting mastery in an academic area (e.g., cheating), failing to properly credit information, research, or ideas to their rightful originators or representing such information, research, or ideas as your own (e.g., plagiarism)."
