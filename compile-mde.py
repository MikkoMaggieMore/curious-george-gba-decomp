# import os
import argparse
import re

parser = argparse.ArgumentParser()
parser.add_argument("file")
args = parser.parse_args()

with open(args.file, "rt") as f:
    text = f.read()

text = re.sub(
    r"\[cn ([0-9]+)\]",
    r'<a id="ref\1-back"><sup>[[\1]](#ref\1)</sup></a>',
    text,
)

text = re.sub(
    r"\[cx ([0-9]+)\]",
    r'<a id="ref\1"></a>\1. <sup>[^](#ref\1-back)</sup> ',
    text,
)

with open(re.sub(".MDE", ".MD", args.file), "w") as f2:
	f2.write(text);