# BGP Simulator
This is a simple C++ based BGP simulator I wrote for my CSE 3150 Course Project.

### Dependencies

This project requires `libcurl` to be installed on your system. On macOS, use [brew](https://brew.sh/) to install it:

```
brew install curl
```

On Linux, use your system package manager to install `libcurl`. Consult your distribution's relevant documentation for instructions on how to do this.

This project also requires `bzip2` to be installed, but both every major Linux distribution and macOS include it. (Also note that this project is not supported or tested to run on Windows.)

### Usage
The simplest way to use the simulator is to simply compile and run;
```
make
./bgpsimulator
```

This will allow you to interactively choose between manual input (allowing you to specify as many or as few AS nodes and connections as you want) and downloading the full dataset from CAIDA.

Alternatively, you may specify manual input using CLI args:

```
make
./bgpsimulator -i/--input "1|2|0|bgp 2|3|0|bgp 3|4|0|bgp"
```

Or specify to download the CAIDA dataset instead using a CLI arg:

```
make
./bgpsimulator -d/--download
```


### IMPORTANT DISCLAIMER
The reason for this repository being published is so that it may serve as a) personal reference, and b) proof that I understand the concepts taught in the course. <u>As such, I do not condone plagarism or academic misconduct in any way</u>. Do not clone, reproduce, or steal the code in this repository, as that is plagarism.

> Per the University of Connecticut's [academic integrity policy](https://community.uconn.edu/the-student-code/the-student-code-appendix-a/), "Academic misconduct is dishonest or unethical academic behavior that includes, but is not limited to, misrepresenting mastery in an academic area (e.g., cheating), failing to properly credit information, research, or ideas to their rightful originators or representing such information, research, or ideas as your own (e.g., plagiarism)."
