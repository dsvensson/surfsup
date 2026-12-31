#pragma once

// FTE's QuakeC VM, running one .dat.
struct Vm {
	explicit Vm(const char *dat); // exits when ezQuake would not run it as it runs here

	unsigned function(const char *name) const;
	float *global(const char *name) const;

	float *parm(int i) const;
	const float *call(unsigned function) const; // the return value's three floats

private:
	struct pubprogfuncs_s *progs;
};
