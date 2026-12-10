if ! [ -f ./nob ]; then gcc ./nob.c -o ./nob; fi
./nob -section 4 -name-only -name hellowait
./nob -section 4 -range 6 -id 1 -name main