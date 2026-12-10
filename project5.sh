if ! [ -f ./nob ]; then gcc ./nob.c -o ./nob; fi
./nob -section 5 -name-only -name philosophers
./nob -section 5 -name-only -name primes