if ! [ -f ./nob ]; then gcc ./nob.c -o ./nob; fi
./nob -section 6 -name-only -name beehive
./nob -section 6 -name-only -name weather