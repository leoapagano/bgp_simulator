# BGP Simulator
This is a simple C++ based BGP simulator I wrote for my CSE 3150 Course Project.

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

Then, simply run `make test`.

### IMPORTANT DISCLAIMER
The reason for this repository being published is so that it may serve as a) personal reference, and b) proof that I understand the concepts taught in the course. <u>As such, I do not condone plagarism or academic misconduct in any way</u>. Do not clone, reproduce, or steal the code in this repository, as that is plagarism.

> Per the University of Connecticut's [academic integrity policy](https://community.uconn.edu/the-student-code/the-student-code-appendix-a/), "Academic misconduct is dishonest or unethical academic behavior that includes, but is not limited to, misrepresenting mastery in an academic area (e.g., cheating), failing to properly credit information, research, or ideas to their rightful originators or representing such information, research, or ideas as your own (e.g., plagiarism)."
