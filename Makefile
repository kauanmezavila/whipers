.PHONY: compile

compile:
	cmake -S . -B build
	cmake --build build
	./build/whispers
