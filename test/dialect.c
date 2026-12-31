// One function for each thing that shared code relies on fteqcc and C++ to
// compile alike.

#include "../shared/defs.h"

pstate_t ps, saved;

const float FLAG_A = 1;
const float FLAG_B = 4;
const float FLAG_C = 64;
const float LIMIT = 0.7f;
static float calls;

// an integer from 0 to 255
static float Small(float x)
{
	x = fabs(x);
	if (x < 256)
		return floor(x);
	return 77;
}

static vector Twice(vector v)
{
	return v * 2.0f;
}

static vector Mix(vector a, vector b)
{
	return vec(a.x - b.y, a.y * b.z, a.z + b.x);
}

static float Count(float x)
{
	calls += 1;
	return x;
}

// structs

vector Struct_Copy(vector a, vector b, float s, float t)
{
	saved = ps;
	ps.origin = a;
	ps.velocity = b;
	ps.jump_held = s;
	ps.waterjumptime = t;
	ps.health = saved.run_next;
	ps.run_state = s;
	ps.run_time = t;
	ps.run_next = a.x;
	saved = ps;
	ps.origin = b;
	ps.run_next = 0;
	ps = saved;
	return saved.origin;
}

vector Struct_Move(vector origin, vector velocity, float t)
{
	ps.origin = origin;
	ps.velocity = velocity;
	ps.origin = ps.origin + ps.velocity * t;
	ps.origin.z += 1;
	ps.velocity.z = ps.velocity.z - 800.0f * t;
	ps.velocity.x = ps.velocity.y;
	return ps.origin;
}

float Struct_Compound(vector v, float s)
{
	ps.velocity = v;
	ps.velocity += v * s;
	ps.velocity *= s;
	ps.velocity -= v;
	ps.velocity.y *= s;
	ps.velocity.x -= ps.velocity.y;
	ps.health = s;
	ps.health -= 10.0f * s;
	return ps.velocity * ps.velocity;
}

// vectors

vector Components(vector v, vector w, float s)
{
	vector r = w;
	r.x = v.z;
	r.y += w.x;
	v.z = s;
	saved.origin = v;
	saved.origin.x = r.y;
	r.z = saved.origin.x + v.z;
	return r;
}

vector Vector_Ops(vector a, vector b, float s)
{
	return a + b * s - s * a + b * (a * b);
}

vector Vector_Divide(vector v, float s)
{
	vector r = v / s;
	r /= s;
	return r;
}

float Vector_Equal(vector a, vector b)
{
	float r = 0;
	if (a == b)
		r += 1;
	if (a != b)
		r += 2;
	if (a == vec(a.x, a.x, a.z))
		r += 4;
	return r;
}

// v = v * v.y would differ in ezQuake's VM, and the loader refuses it
vector Vector_Scale_By_Own(vector v)
{
	float s = v.y;
	v = v * s;
	return v;
}

vector Vector_Choose(vector a, vector b, float s)
{
	return (s > 1) ? a : b;
}

// literals, globals

float Literals(float x)
{
	float r = x * 0.1f + 0.7f;
	r = r + 0.001f * x - 16777217.0f * 0.3f;
	r = r + 1.0f / 3.0f + 4.0f * (0.1f + 0.2f);
	if (x > LIMIT)
		r = -0.03125f;
	return r;
}

float Statics(float x)
{
	calls = x;
	Count(x);
	Count(x);
	return calls;
}

// functions

vector Two_Calls(vector a, vector b)
{
	return Twice(a) + Twice(b);
}

vector Nested_Calls(vector a, vector b)
{
	vector r = Mix(Twice(a), Mix(b, Twice(b)));
	r = Mix(r, Twice(Mix(a, b))) + Mix(a, a) * (Twice(a) * Twice(b));
	return r;
}

float Locals(float x, vector v)
{
	float n = 0;
	float m = 3;
	vector sum = vec(0, 0, 0);
	n += 1;
	m += n;
	sum = sum + v;
	x = x + n;
	v.x = x;
	return m + x + sum.x + v.x;
}

float Scopes(float x)
{
	float r = 1;
	for (float i = 0; i < 3; i += 1)
		r += i;
	for (float i = 5; i < 7; i += 1) {
		float n = i * x;
		r += n;
	}
	if (x > 0) {
		float n = 9;
		r += n;
	} else {
		float n = 11;
		r -= n;
	}
	return r;
}

// truth

float Short_Circuit(float x, float y)
{
	calls = 0;
	if ((x > 0) && (Count(y) > 0))
		calls += 10;
	if ((x > 0) || (Count(y) > 0))
		calls += 100;
	if (((x > 1) || (Count(y) > 2)) && ((y > 3) || (Count(x) < 0)))
		calls += 1000;
	return calls;
}

float Logic_Values(float x, float y)
{
	float both = (x > 0) && (y > 0);
	float either = (x > y) || (y > 5);
	float neither = !((x > 0) || (y > 0));
	return both + 2 * either + 4 * neither + 8 * (x <= y);
}

// if (!x) would differ for x = -0, which fteqcc takes for nonzero there
float Truth(float x)
{
	float r = !x;
	if (x)
		r += 2;
	if (x != 0)
		r += 4;
	if (x == 0)
		r += 8;
	r += x ? 16 : 32;
	while (x) {
		x = 0;
		r += 64;
	}
	return r;
}

// -x alone would differ: it is 0 - x in QuakeC, so +0 for x = 0
vector Negate(vector v, float x)
{
	vector r = -v;
	r.x += 0.0f - x;
	r.y = 0.0f - r.y;
	r.z = 5.0f - (0.0f - x);
	return r;
}

float Precedence(float x, float y, float z)
{
	float r = 0;
	if (!(x > 0) == (y > 0))
		r += 1;
	r += ((x > 0) || ((y > 0) && (z > 0))) ? 2 : 4;
	r += x > 0 && y > 0 ? 8 : 16;
	r += x > 0 || y > 0 ? 32 : 64;
	r += x + y * z - x / 3.0f;
	return r;
}

// control flow

float Loops(float x)
{
	float n = 0;
	float i;
	for (i = 1; i <= 27; i += 1) {
		if (i == 5)
			continue;
		if (i * 10 > x)
			break;
		n += i;
	}
	while (n > 40)
		n = floor(n / 2);
	do
		n += 1;
	while (n < 3);
	return n + i;
}

float If_Chain(float x)
{
	x = Small(x);
	if (x == FLAG_A)
		return 10;
	else if (x == FLAG_B)
		return 20;
	else if (x < FLAG_C)
		return 30;
	return 40;
}

// numbers

float Bits(float x, float y)
{
	x = Small(x);
	float r = 0;
	if (bit(x, FLAG_A))
		r += 1;
	if (bit(x, FLAG_B) && !bit(x, FLAG_C))
		r += 2;
	if (bit(x, Small(y)))
		r += 4;
	return r;
}

float Halve(float x)
{
	float ms = Small(x);
	float steps = 1;
	while (ms > 50) {
		ms = floor(ms / 2);
		steps *= 2;
	}
	return ms / 1000 + steps;
}

float Divide(float x, float y)
{
	return x / y;
}

vector Builtins(float x)
{
	return vec(floor(x), ceil(x), sqrt(fabs(x)));
}

float Rint(float x)
{
	if (fabs(x) < 1000000000.0f)
		return rint(x);
	return 0;
}

vector Normalize(vector v)
{
	float length = sqrt(v * v);
	if (length != 0)
		v = v * (1.0f / length);
	return v;
}

float Six_Parameters(float kind, vector mins, vector maxs, vector v, vector a, float f)
{
	kind = Small(kind);
	if ((ps.origin.x > maxs.x) || (ps.origin.y > maxs.y) || (ps.origin.z > maxs.z))
		ps.origin = v;
	if ((ps.origin.x < mins.x) || (ps.origin.y < mins.y) || (ps.origin.z < mins.z))
		return 0;
	if (kind > 128)
		ps.velocity = a;
	else
		ps.health = f;
	return kind;
}

#ifdef __FTEQCC__
float floats[64];
vector vectors[64];

vector Client_Arrays(float index, float f, vector v)
{
	float i = Small(index);
	while (i >= 64)
		i -= 64;
	floats[i] = f;
	vectors[i] = v;
	// vectors[63 - i] + vectors[i] would lose the y and z of the first
	vector other = vectors[63 - i];
	vector own = vectors[i];
	return other + own * floats[63 - i];
}

// fteextensions.qc demands it
void CSQC_Input_Frame(void)
{
}
#endif
