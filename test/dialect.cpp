// Runs the same function natively and as bytecode on the same inputs. Every
// bit of the result and of the player state must agree.

#include "server/qc.hpp"
#include "vm.hpp"

#include "dialect.c"

#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <tuple>

static constexpr int CASES = 300'000;

static std::mt19937 rng(1037);
static int failures;

static void random_value(float &f)
{
	const std::uint32_t bits = rng();
	const float sign = (bits & 1) != 0 ? -1.0f : 1.0f;
	const float unit = static_cast<float>(bits >> 8) * 0x1p-24f;
	switch (rng() % 8) {
	case 0: f = sign * 0.0f; break;
	case 1: f = sign * static_cast<float>(bits >> 24); break; // small integers
	case 2: f = sign * (static_cast<float>(bits >> 24) + 0.5f); break;
	case 3: f = sign * unit; break;
	case 4: f = std::bit_cast<float>(bits & 0x80ffffff); break; // zero, denormals and the smallest normals
	case 5: // any finite number
		f = std::bit_cast<float>(bits);
		if (!std::isfinite(f))
			f = sign;
		break;
	default: f = sign * unit * 4096.0f; break; // coordinates and speeds
	}
}

static void random_value(vector &v)
{
	random_value(v.x);
	random_value(v.y);
	random_value(v.z);
	if (rng() % 8 == 0)
		v.y = v.x;
}

template <class T> static T random_value()
{
	T value;
	random_value(value);
	return value;
}

template <class T> static void print(const char *what, const T &value)
{
	std::array<float, sizeof(T) / sizeof(float)> f;
	std::memcpy(&f, &value, sizeof value);
	std::printf("  %-8s", what);
	for (float x : f)
		std::printf(" %.9g (%08x)", static_cast<double>(x), std::bit_cast<std::uint32_t>(x));
	std::printf("\n");
}

template <class R, class... Args> static void compare(const Vm &vm, const char *name, R (*native)(Args...))
{
	const unsigned function = vm.function(name);
	float *vm_ps = vm.global("ps.origin"); // members are globals of their own, in order
	ps = {};
	std::memcpy(vm_ps, &ps, sizeof ps);

	for (int i = 0; i < CASES; i++) {
		const std::tuple<Args...> args{random_value<Args>()...};
		std::apply([&](const Args &...arg) {
			int parm = 0;
			(std::memcpy(vm.parm(parm++), &arg, sizeof arg), ...);
		}, args);

		R bytecode_result;
		std::memcpy(&bytecode_result, vm.call(function), sizeof(R));
		pstate_t bytecode_ps;
		std::memcpy(&bytecode_ps, vm_ps, sizeof ps);
		const R native_result = std::apply(native, args);

		if (std::memcmp(&native_result, &bytecode_result, sizeof(R)) != 0
			|| std::memcmp(&ps, &bytecode_ps, sizeof ps) != 0) {
			std::printf("%s: case %d differs\n", name, i);
			std::apply([](const Args &...arg) { (print("argument", arg), ...); }, args);
			print("native", native_result);
			print("bytecode", bytecode_result);
			print("ps", ps);
			print("ps", bytecode_ps);
			failures++;
			return;
		}
	}
	std::printf("%s: %d cases agree\n", name, CASES);
}

int main(int argc, char **argv)
{
	if (argc != 2) {
		std::printf("usage: pmove_diff dialect.dat\n");
		return 2;
	}
	const Vm vm(argv[1]);

#define COMPARE(function) compare(vm, #function, function)
	COMPARE(Struct_Copy);
	COMPARE(Struct_Move);
	COMPARE(Struct_Compound);
	COMPARE(Components);
	COMPARE(Vector_Ops);
	COMPARE(Vector_Divide);
	COMPARE(Vector_Equal);
	COMPARE(Vector_Scale_By_Own);
	COMPARE(Vector_Choose);
	COMPARE(Literals);
	COMPARE(Statics);
	COMPARE(Two_Calls);
	COMPARE(Nested_Calls);
	COMPARE(Locals);
	COMPARE(Scopes);
	COMPARE(Short_Circuit);
	COMPARE(Logic_Values);
	COMPARE(Truth);
	COMPARE(Negate);
	COMPARE(Precedence);
	COMPARE(Loops);
	COMPARE(If_Chain);
	COMPARE(Bits);
	COMPARE(Halve);
	COMPARE(Divide);
	COMPARE(Builtins);
	COMPARE(Rint);
	COMPARE(Normalize);
	COMPARE(Six_Parameters);

	// What client code may use beyond the shared dialect: arrays.
	compare(vm, "Client_Arrays", +[](float index, float f, vector v) {
		static std::array<float, 64> floats;
		static std::array<vector, 64> vectors;
		const auto i = static_cast<std::size_t>(Small(index)) % 64;
		floats[i] = f;
		vectors[i] = v;
		return vectors[63 - i] + vectors[i] * floats[63 - i];
	});
	return failures != 0;
}
