# Notice:

I may rewrite this whole thing if I gain interest again, if you want to help, contact me at maggiebite236@gmail.com

This mainly only exists to help me understand how the game works.

# Decompiled "source code" from Curious George (GBA)

Contains source that compiles into Curious George GBA

# How it was made

First, I gave Claude Code Pro the Reverse Engineer Anything project.
It used Ghidra to convert the ARM7TDMI machine code into Pseudo-C

I then told it to try to convert the Pseudo-C into C++ (The language the game was written in)<a id="ref1-back"><sup>[[1]](#ref1)</sup></a>

After about 2 days (including 5-hour usage limits) it gave me a partially functioning recompile.

The entire day after that, I was playtesting and giving it bugs to patch.

Right now it's (at least almost) in a fully playable state, I was able to get to the end and credits, so it's beatable.

# Building

You will need arm-none-eabi-g++. I recommend getting them from here: https://github.com/xpack-dev-tools/arm-none-eabi-gcc-xpack/releases/tag/v13.2.1-1.1

(It would technically be more accurate to use an old version of gcc, but for right now v13 gets the job done)

Quick downloads:

> [darwin arm64 (macos apple silicon) (confirmed)](https://github.com/xpack-dev-tools/arm-none-eabi-gcc-xpack/releases/download/v13.2.1-1.1/xpack-arm-none-eabi-gcc-13.2.1-1.1-darwin-arm64.tar.gz)

> [darwin x64 (macos intel) (unconfirmed)](https://github.com/xpack-dev-tools/arm-none-eabi-gcc-xpack/releases/download/v13.2.1-1.1/xpack-arm-none-eabi-gcc-13.2.1-1.1-darwin-x64.tar.gz)

> [linux arm32 (unconfirmed)](https://github.com/xpack-dev-tools/arm-none-eabi-gcc-xpack/releases/download/v13.2.1-1.1/xpack-arm-none-eabi-gcc-13.2.1-1.1-linux-arm.tar.gz)

> [linux arm64 (unconfirmed)](https://github.com/xpack-dev-tools/arm-none-eabi-gcc-xpack/releases/download/v13.2.1-1.1/xpack-arm-none-eabi-gcc-13.2.1-1.1-linux-arm64.tar.gz)

> [linux x64 (unconfirmed)](https://github.com/xpack-dev-tools/arm-none-eabi-gcc-xpack/releases/download/v13.2.1-1.1/xpack-arm-none-eabi-gcc-13.2.1-1.1-linux-x64.tar.gz)

> [windows x64 (confirmed)](https://github.com/xpack-dev-tools/arm-none-eabi-gcc-xpack/releases/download/v13.2.1-1.1/xpack-arm-none-eabi-gcc-13.2.1-1.1-win32-x64.zip)

Decompress it, then put it somewhere it won't get deleted (unless you want that)

Type into your terminal

`git clone https://github.com/MikkoMaggieMore/curious-george-gba-decomp.git`

`cd curious-george-gba-decomp`

It's already risky enough having functionally identical source code to Curious George, but for now there's no way to compile new assets aside from code into the game with the provided tools. I don't give a fuck where you find the rom (The copyright owners also probably don't have time for this).

Get a ROM of the USA copy of Curious George GBA. It can only be the USA copy. Copy it to the /baserom/ folder

Then copy the path of your g++ release e.g /Applications/xpack-arm-none-eabi-gcc-13.2.1-1.1/arm-none-eabi/bin/ and then append "arm-none-eabi-"

Then compile with 

`make rom ARM_PREFIX=/Applications/xpack-arm-none-eabi-gcc-13.2.1-1.1/arm-none-eabi/bin/arm-none-eabi-`

(or whatever your path is)

The built ROM will be in /build/

# Contributing

Please help the project out by reviewing the code for anything shitty the ai might have done and create pull requests that fix it.

I plan to try to format the code a little better since it did a really bad job

Right now the code is:

`2,819/2,819 (100%) functions reimplemented` and 

`0/111 (0%) files refactored (by a person)`

# References

<a id="ref1"></a>1. <sup>[^](#ref1-back)</sup> The original ROM contains a list of class names in plain text that gcc left in.
