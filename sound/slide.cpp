// Writes the grains of sound that client/slide.c makes the slide of:
// slide <directory>
//
// Each is noise through resonators at a note and its next two harmonics, over a
// little deeper noise: as one blows over a bottle, neither a hiss nor a whistle.
// There is nothing above 5 kHz, which is all that the engine's default of
// 11 kHz can play. The same files come out every time.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <numbers>
#include <string>
#include <vector>

// as client/slide.c has them
constexpr double GRAIN_SECONDS = 0.24;
constexpr int TAKES = 3;
constexpr std::array NOTES{196.00, 220.00, 246.94, 293.66, 329.63, 392.00, 440.00, 493.88, 587.33, 659.26, 783.99};

constexpr int RATE = 22050;
constexpr int LENGTH = static_cast<int>(GRAIN_SECONDS * RATE);
constexpr double PI = std::numbers::pi;

using Samples = std::vector<double>;

static double noise() // from -1 to 1
{
	static std::uint32_t state = 1037;
	state = state * 1664525 + 1013904223;
	return state / 2147483648.0 - 1;
}

static double level(const Samples &samples)
{
	double sum = 0;
	for (double s : samples)
		sum += s * s;
	return std::sqrt(sum / static_cast<double>(samples.size()));
}

// Noise around a frequency, twice through a two-pole resonator, at a level of 1.
static Samples band(double frequency, double width)
{
	const double r = std::exp(-PI * width / RATE);
	const double a = 2 * r * std::cos(2 * PI * frequency / RATE), b = -r * r;
	std::array<double, 2> x{}, y{};
	Samples samples;
	for (int i = -RATE; i < LENGTH; i++) { // a second to get going
		const double first = noise() + a * x[0] + b * x[1];
		const double second = first + a * y[0] + b * y[1];
		x = {first, x[0]};
		y = {second, y[0]};
		if (i >= 0)
			samples.push_back(second);
	}
	const double scale = 1 / level(samples);
	for (double &s : samples)
		s *= scale;
	return samples;
}

static Samples blown(double note)
{
	// A band much narrower is a pure tone, and two grains of one fade into each
	// other in step or out of it, as it happens: the note would wobble.
	const double width = std::max(40.0, note / 10);
	const Samples first = band(note, width), second = band(2 * note, 1.5 * width), third = band(3 * note, 2 * width),
		body = band(150, 200);
	Samples samples(LENGTH);
	for (std::size_t i = 0; i < samples.size(); i++)
		samples[i] = first[i] + 0.35 * second[i] + 0.15 * third[i] + 0.2 * body[i];
	return samples;
}

// The loudest fiftieth of a second over the quietest.
static double unevenness(const Samples &samples)
{
	constexpr int SPAN = RATE / 50;
	double low = level(samples), high = low;
	for (auto from = samples.begin(); samples.end() - from >= SPAN; from += SPAN) {
		const double here = level({from, from + SPAN});
		low = std::min(low, here);
		high = std::max(high, here);
	}
	return high / low;
}

static Samples grain(double note)
{
	// All noise is now louder and now softer, some of it much. A grain is heard
	// over and over, so it is the steadiest of a few.
	Samples samples = blown(note);
	for (int tries = 1; tries < 8; tries++) {
		const Samples other = blown(note);
		if (unevenness(other) < unevenness(samples))
			samples = other;
	}

	// Two of these windows, half a grain apart, have a constant power. Without the
	// offset that it leaves, the grain would thump.
	const auto window = [](std::size_t i) { return std::sin(PI * (static_cast<double>(i) + 0.5) / LENGTH); };
	double sum = 0, windows = 0;
	for (std::size_t i = 0; i < samples.size(); i++) {
		sum += samples[i] * window(i);
		windows += window(i);
	}
	for (std::size_t i = 0; i < samples.size(); i++)
		samples[i] = (samples[i] - sum / windows) * window(i);

	// The ear takes higher notes for louder.
	const double scale = 0.16 * std::sqrt(NOTES[0] / note) / level(samples);
	for (double &s : samples)
		s *= scale;
	return samples;
}

static void write(const std::string &name, const Samples &samples)
{
	std::ofstream file(name, std::ios::binary);
	const auto put = [&](std::uint32_t value, int bytes) {
		for (; bytes > 0; bytes--, value >>= 8)
			file.put(static_cast<char>(value & 255));
	};
	const auto size = static_cast<std::uint32_t>(2 * samples.size());
	file << "RIFF";
	put(36 + size, 4);
	file << "WAVEfmt ";
	put(16, 4);
	put(1, 2); // PCM
	put(1, 2); // channel
	put(RATE, 4);
	put(2 * RATE, 4);
	put(2, 2);
	put(16, 2);
	file << "data";
	put(size, 4);
	for (double s : samples)
		put(static_cast<std::uint32_t>(std::lround(s * 32767)), 2);
}

int main(int argc, char **argv)
{
	if (argc != 2) {
		std::printf("usage: slide directory\n");
		return 2;
	}
	for (std::size_t note = 0; note < NOTES.size(); note++) {
		for (int take = 0; take < TAKES; take++) {
			std::array<char, 16> name;
			std::snprintf(name.data(), name.size(), "/slide%02d%c.wav", static_cast<int>(note), 'a' + take);
			write(argv[1] + std::string(name.data()), grain(NOTES[note]));
		}
	}
}
