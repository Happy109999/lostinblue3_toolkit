# lost in blue 3 toolkit
A toolkit for extracting and rebuilng lost in blue 3 specific file formats



Usage:
ssam-extract: extracts ssam encoded .dat files. usage: ssam-extract inputdatfile outputdir
ssam-rebuild: rebuilds and ssam encoded directory to an ssam encoded .dat file. usage: ssam-rebuild inpitdir output.dat
msd-dump: for extracing msd dialouge files into .txt files. usage: msd-dump input.msd output.txt
msd-build: Builds a valid .msd file from a .txt file. Usage: msd-build input.txt output.msd
nmdp-unwrap: Used for decoding weirdly encoded ds 3d model related files (like nsbmd files). usage (note for this example this comand is for decoding an nmdp fiel to and nsbmd file extensions may vary): nmdp-unwrap in.nmdp out.nsbmd
nmdp-wrap: does the opisoite of nmdp-unwrap. Usage: nmdp-wrap in.nsbmd out.nmdp
