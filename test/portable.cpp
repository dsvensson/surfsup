// Loads a .dat as every other test does, which fails when ezQuake would not run
// it as FTE's VM runs it here.

#include "vm.hpp"

#include <cstdio>

int main(int argc, char **argv)
{
	if (argc != 2) {
		std::printf("usage: portable csprogs.dat\n");
		return 2;
	}
	Vm vm(argv[1]);
	return 0;
}
