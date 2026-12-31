#include "vm.hpp"
#include "qclib.hpp"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>

static std::vector<char> read_file(const char *name)
{
	std::ifstream file(name, std::ios::binary);
	return {std::istreambuf_iterator<char>(file), {}};
}

static void *PDECL read_progs(const char *name, unsigned char *(PDECL *allocate)(void *, size_t), void *context,
	size_t *size, pbool)
{
	const std::vector<char> data = read_file(name);
	*size = data.size();
	unsigned char *buffer = allocate(context, data.size());
	std::memcpy(buffer, data.data(), data.size());
	return buffer;
}

[[noreturn]] static void VARGS die(const char *format, ...)
{
	va_list args;
	va_start(args, format);
	std::vprintf(format, args);
	va_end(args);
	std::exit(1);
}

// ezQuake loads version 6 and its 66 opcodes only. It also computes v * f in
// place, one component at a time: when the result overwrites f, as in
// v = v * v.x, the later components see the new f. FTE's VM reads f once.
static void check_portable(const char *dat)
{
	const std::vector<char> data = read_file(dat);
	dprograms_t header;
	if (data.size() < sizeof header)
		die("%s: not a progs file\n", dat);
	std::memcpy(&header, data.data(), sizeof header);
	if (header.version != PROG_VERSION)
		die("%s: progs version %d, not %d\n", dat, header.version, PROG_VERSION);

	for (unsigned i = 0; i < header.numstatements; i++) {
		dstatement16_t s;
		std::memcpy(&s, &data[header.ofs_statements + i * sizeof s], sizeof s);
		if (s.op > OP_BITOR_F)
			die("%s: opcode %d is not in version 6\n", dat, s.op);
		const int scalar = s.op == OP_MUL_FV ? s.a : s.op == OP_MUL_VF ? s.b : -1;
		if (scalar >= s.c && scalar < s.c + 3)
			die("%s: statement %u scales a vector in place by its own component\n", dat, i);
	}
}

Vm::Vm(const char *dat)
{
	check_portable(dat);

	static progparms_t host{};
	host.progsversion = PROGSTRUCT_VERSION;
	host.ReadFile = read_progs;
	host.Printf = std::printf;
	host.DPrintf = std::printf;
	host.Sys_Error = die;
	host.Abort = die;
	host.memalloc = [](int size) { return std::calloc(1, static_cast<size_t>(size)); };
	host.memfree = std::free;
	host.globalbuiltins = builtins;
	host.numglobalbuiltins = NUM_BUILTINS;

	progs = InitProgs(&host);
	progs->Configure(progs, 16 << 20, 1, false);
	if (progs->LoadProgs(progs, dat) < 0)
		die("%s: not loaded\n", dat);
	progs->TempString(progs, ""); // with none at all, every call ends in a garbage collection
}

unsigned Vm::function(const char *name) const
{
	const func_t function = progs->FindFunction(progs, name, PR_ANY);
	if (!function)
		die("no function %s\n", name);
	return function;
}

float *Vm::global(const char *name) const
{
	eval_t *global = progs->FindGlobal(progs, name, PR_ANY, nullptr);
	if (!global)
		die("no global %s\n", name);
	return &global->_float;
}

float *Vm::parm(int i) const
{
	return reinterpret_cast<float *>(progs->globals(progs, PR_CURRENT)) + OFS_PARM0 + 3 * i;
}

const float *Vm::call(unsigned function) const
{
	progs->ExecuteProgram(progs, function);
	return reinterpret_cast<float *>(progs->globals(progs, PR_CURRENT)) + OFS_RETURN;
}
