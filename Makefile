compile:
	cmake -S . -B build
	cmake --build build

run: compile
	./build/whispers
