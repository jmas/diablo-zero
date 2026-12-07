#include "gh0st.h"

#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>

#include <SDL.h>

namespace devilution {
namespace {

// The shell hands this app the device's keyboard (Direct keyboard), so the
// keys come from evdev and go into SDL as if a video driver had read them.

struct Input {
	int fd = -1;
	bool keys = false;
	bool pointer = false;
	std::string path;
	dev_t device = 0;
	ino_t inode = 0;
};

Input inputs[16];
int inputCount = 0;
std::uint64_t scannedAt = 0;

// The game is 640x480; the panel is 320x170. One panel width of travel is
// about two game widths, which is what a pointer on a 2.9 inch screen needs.
float sensitivity = 2.0F;
bool debug = false;
int cursorX = 320;
int cursorY = 240;
bool shift = false;
bool caps = false;

constexpr std::pair<std::uint16_t, SDL_Scancode> KeyMap[] = {
	{ KEY_ESC, SDL_SCANCODE_ESCAPE },
	{ KEY_1, SDL_SCANCODE_1 },
	{ KEY_2, SDL_SCANCODE_2 },
	{ KEY_3, SDL_SCANCODE_3 },
	{ KEY_4, SDL_SCANCODE_4 },
	{ KEY_5, SDL_SCANCODE_5 },
	{ KEY_6, SDL_SCANCODE_6 },
	{ KEY_7, SDL_SCANCODE_7 },
	{ KEY_8, SDL_SCANCODE_8 },
	{ KEY_9, SDL_SCANCODE_9 },
	{ KEY_0, SDL_SCANCODE_0 },
	{ KEY_MINUS, SDL_SCANCODE_MINUS },
	{ KEY_EQUAL, SDL_SCANCODE_EQUALS },
	{ KEY_BACKSPACE, SDL_SCANCODE_BACKSPACE },
	{ KEY_TAB, SDL_SCANCODE_TAB },
	{ KEY_Q, SDL_SCANCODE_Q },
	{ KEY_W, SDL_SCANCODE_W },
	{ KEY_E, SDL_SCANCODE_E },
	{ KEY_R, SDL_SCANCODE_R },
	{ KEY_T, SDL_SCANCODE_T },
	{ KEY_Y, SDL_SCANCODE_Y },
	{ KEY_U, SDL_SCANCODE_U },
	{ KEY_I, SDL_SCANCODE_I },
	{ KEY_O, SDL_SCANCODE_O },
	{ KEY_P, SDL_SCANCODE_P },
	{ KEY_LEFTBRACE, SDL_SCANCODE_LEFTBRACKET },
	{ KEY_RIGHTBRACE, SDL_SCANCODE_RIGHTBRACKET },
	{ KEY_ENTER, SDL_SCANCODE_RETURN },
	{ KEY_LEFTCTRL, SDL_SCANCODE_LCTRL },
	{ KEY_A, SDL_SCANCODE_A },
	{ KEY_S, SDL_SCANCODE_S },
	{ KEY_D, SDL_SCANCODE_D },
	{ KEY_F, SDL_SCANCODE_F },
	{ KEY_G, SDL_SCANCODE_G },
	{ KEY_H, SDL_SCANCODE_H },
	{ KEY_J, SDL_SCANCODE_J },
	{ KEY_K, SDL_SCANCODE_K },
	{ KEY_L, SDL_SCANCODE_L },
	{ KEY_SEMICOLON, SDL_SCANCODE_SEMICOLON },
	{ KEY_APOSTROPHE, SDL_SCANCODE_APOSTROPHE },
	{ KEY_GRAVE, SDL_SCANCODE_GRAVE },
	{ KEY_LEFTSHIFT, SDL_SCANCODE_LSHIFT },
	{ KEY_BACKSLASH, SDL_SCANCODE_BACKSLASH },
	{ KEY_Z, SDL_SCANCODE_Z },
	{ KEY_X, SDL_SCANCODE_X },
	{ KEY_C, SDL_SCANCODE_C },
	{ KEY_V, SDL_SCANCODE_V },
	{ KEY_B, SDL_SCANCODE_B },
	{ KEY_N, SDL_SCANCODE_N },
	{ KEY_M, SDL_SCANCODE_M },
	{ KEY_COMMA, SDL_SCANCODE_COMMA },
	{ KEY_DOT, SDL_SCANCODE_PERIOD },
	{ KEY_SLASH, SDL_SCANCODE_SLASH },
	{ KEY_RIGHTSHIFT, SDL_SCANCODE_RSHIFT },
	{ KEY_LEFTALT, SDL_SCANCODE_LALT },
	{ KEY_SPACE, SDL_SCANCODE_SPACE },
	{ KEY_CAPSLOCK, SDL_SCANCODE_CAPSLOCK },
	{ KEY_F1, SDL_SCANCODE_F1 },
	{ KEY_F2, SDL_SCANCODE_F2 },
	{ KEY_F3, SDL_SCANCODE_F3 },
	{ KEY_F4, SDL_SCANCODE_F4 },
	{ KEY_F5, SDL_SCANCODE_F5 },
	{ KEY_F6, SDL_SCANCODE_F6 },
	{ KEY_F7, SDL_SCANCODE_F7 },
	{ KEY_F8, SDL_SCANCODE_F8 },
	{ KEY_F9, SDL_SCANCODE_F9 },
	{ KEY_F10, SDL_SCANCODE_F10 },
	{ KEY_F11, SDL_SCANCODE_F11 },
	{ KEY_F12, SDL_SCANCODE_F12 },
	{ KEY_RIGHTCTRL, SDL_SCANCODE_RCTRL },
	{ KEY_RIGHTALT, SDL_SCANCODE_RALT },
	{ KEY_HOME, SDL_SCANCODE_HOME },
	{ KEY_UP, SDL_SCANCODE_UP },
	{ KEY_PAGEUP, SDL_SCANCODE_PAGEUP },
	{ KEY_LEFT, SDL_SCANCODE_LEFT },
	{ KEY_RIGHT, SDL_SCANCODE_RIGHT },
	{ KEY_END, SDL_SCANCODE_END },
	{ KEY_DOWN, SDL_SCANCODE_DOWN },
	{ KEY_PAGEDOWN, SDL_SCANCODE_PAGEDOWN },
	{ KEY_INSERT, SDL_SCANCODE_INSERT },
	{ KEY_DELETE, SDL_SCANCODE_DELETE },
};

SDL_Scancode ScancodeOf(std::uint16_t code)
{
	for (const auto &entry : KeyMap)
		if (entry.first == code)
			return entry.second;
	return SDL_SCANCODE_UNKNOWN;
}

/** The character a key produces on the Cardputer's US layout, 0 for none. */
char CharacterOf(SDL_Scancode scancode, bool upper, bool shifted)
{
	const bool capital = upper != shifted;
	switch (scancode) {
	case SDL_SCANCODE_A: return capital ? 'A' : 'a';
	case SDL_SCANCODE_B: return capital ? 'B' : 'b';
	case SDL_SCANCODE_C: return capital ? 'C' : 'c';
	case SDL_SCANCODE_D: return capital ? 'D' : 'd';
	case SDL_SCANCODE_E: return capital ? 'E' : 'e';
	case SDL_SCANCODE_F: return capital ? 'F' : 'f';
	case SDL_SCANCODE_G: return capital ? 'G' : 'g';
	case SDL_SCANCODE_H: return capital ? 'H' : 'h';
	case SDL_SCANCODE_I: return capital ? 'I' : 'i';
	case SDL_SCANCODE_J: return capital ? 'J' : 'j';
	case SDL_SCANCODE_K: return capital ? 'K' : 'k';
	case SDL_SCANCODE_L: return capital ? 'L' : 'l';
	case SDL_SCANCODE_M: return capital ? 'M' : 'm';
	case SDL_SCANCODE_N: return capital ? 'N' : 'n';
	case SDL_SCANCODE_O: return capital ? 'O' : 'o';
	case SDL_SCANCODE_P: return capital ? 'P' : 'p';
	case SDL_SCANCODE_Q: return capital ? 'Q' : 'q';
	case SDL_SCANCODE_R: return capital ? 'R' : 'r';
	case SDL_SCANCODE_S: return capital ? 'S' : 's';
	case SDL_SCANCODE_T: return capital ? 'T' : 't';
	case SDL_SCANCODE_U: return capital ? 'U' : 'u';
	case SDL_SCANCODE_V: return capital ? 'V' : 'v';
	case SDL_SCANCODE_W: return capital ? 'W' : 'w';
	case SDL_SCANCODE_X: return capital ? 'X' : 'x';
	case SDL_SCANCODE_Y: return capital ? 'Y' : 'y';
	case SDL_SCANCODE_Z: return capital ? 'Z' : 'z';
	case SDL_SCANCODE_1: return shifted ? '!' : '1';
	case SDL_SCANCODE_2: return shifted ? '@' : '2';
	case SDL_SCANCODE_3: return shifted ? '#' : '3';
	case SDL_SCANCODE_4: return shifted ? '$' : '4';
	case SDL_SCANCODE_5: return shifted ? '%' : '5';
	case SDL_SCANCODE_6: return shifted ? '^' : '6';
	case SDL_SCANCODE_7: return shifted ? '&' : '7';
	case SDL_SCANCODE_8: return shifted ? '*' : '8';
	case SDL_SCANCODE_9: return shifted ? '(' : '9';
	case SDL_SCANCODE_0: return shifted ? ')' : '0';
	case SDL_SCANCODE_SPACE: return ' ';
	case SDL_SCANCODE_MINUS: return shifted ? '_' : '-';
	case SDL_SCANCODE_EQUALS: return shifted ? '+' : '=';
	case SDL_SCANCODE_LEFTBRACKET: return shifted ? '{' : '[';
	case SDL_SCANCODE_RIGHTBRACKET: return shifted ? '}' : ']';
	case SDL_SCANCODE_BACKSLASH: return shifted ? '|' : '\\';
	case SDL_SCANCODE_SEMICOLON: return shifted ? ':' : ';';
	case SDL_SCANCODE_APOSTROPHE: return shifted ? '"' : '\'';
	case SDL_SCANCODE_GRAVE: return shifted ? '~' : '`';
	case SDL_SCANCODE_COMMA: return shifted ? '<' : ',';
	case SDL_SCANCODE_PERIOD: return shifted ? '>' : '.';
	case SDL_SCANCODE_SLASH: return shifted ? '?' : '/';
	default: return 0;
	}
}

void QueueKey(SDL_Scancode scancode, bool down)
{
	if (scancode == SDL_SCANCODE_UNKNOWN)
		return;

	SDL_Event event {};
	event.type = down ? SDL_KEYDOWN : SDL_KEYUP;
	event.key.timestamp = SDL_GetTicks();
	event.key.state = down ? SDL_PRESSED : SDL_RELEASED;
	event.key.repeat = 0;
	event.key.keysym.scancode = scancode;
	event.key.keysym.sym = SDL_GetKeyFromScancode(scancode);
	event.key.keysym.mod = static_cast<std::uint16_t>(shift ? KMOD_SHIFT : 0);
	const int pushed = SDL_PushEvent(&event);
	if (debug)
		std::fprintf(stderr, "gh0st: key %s sym %d push %d\n", SDL_GetScancodeName(scancode),
		    static_cast<int>(event.key.keysym.sym), pushed);

	if (!down)
		return;
	const char character = CharacterOf(scancode, caps, shift);
	if (character == 0)
		return;

	SDL_Event text {};
	text.type = SDL_TEXTINPUT;
	text.text.timestamp = SDL_GetTicks();
	text.text.text[0] = character;
	SDL_PushEvent(&text);
}

void QueueButton(std::uint16_t button, bool down)
{
	int sdl;
	switch (button) {
	case BTN_LEFT: sdl = SDL_BUTTON_LEFT; break;
	case BTN_MIDDLE: sdl = SDL_BUTTON_MIDDLE; break;
	case BTN_RIGHT: sdl = SDL_BUTTON_RIGHT; break;
	default: return;
	}
	SDL_Event event {};
	event.type = down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
	event.button.timestamp = SDL_GetTicks();
	event.button.state = down ? SDL_PRESSED : SDL_RELEASED;
	event.button.button = static_cast<std::uint8_t>(sdl);
	event.button.clicks = 1;
	event.button.x = cursorX;
	event.button.y = cursorY;
	SDL_PushEvent(&event);
}

void MoveCursor(int dx, int dy)
{
	if (dx == 0 && dy == 0)
		return;
	cursorX = std::clamp(cursorX + dx, 0, 639);
	cursorY = std::clamp(cursorY + dy, 0, 479);

	SDL_Event event {};
	event.type = SDL_MOUSEMOTION;
	event.motion.timestamp = SDL_GetTicks();
	event.motion.x = cursorX;
	event.motion.y = cursorY;
	event.motion.xrel = dx;
	event.motion.yrel = dy;
	const int pushed = SDL_PushEvent(&event);
	if (debug)
		std::fprintf(stderr, "gh0st: motion %d,%d push %d\n", cursorX, cursorY, pushed);
}

void QueueWheel(int notches)
{
	SDL_Event event {};
	event.type = SDL_MOUSEWHEEL;
	event.wheel.timestamp = SDL_GetTicks();
	event.wheel.direction = SDL_MOUSEWHEEL_NORMAL;
	event.wheel.y = notches;
	SDL_PushEvent(&event);
}

bool HasBit(const unsigned long *bits, int bit)
{
	return ((bits[bit / (8 * sizeof(unsigned long))] >> (bit % (8 * sizeof(unsigned long)))) & 1UL) != 0;
}

void DropInput(int index)
{
	close(inputs[index].fd);
	for (int i = index; i + 1 < inputCount; ++i)
		inputs[i] = inputs[i + 1];
	--inputCount;
}

void AddDevice(const std::string &path)
{
	struct stat info {};
	if (stat(path.c_str(), &info) < 0)
		return;

	for (int i = 0; i < inputCount; ++i) {
		if (inputs[i].path != path)
			continue;
		// The same node, reopened: a mouse pulled out and put back.
		if (inputs[i].inode == info.st_ino && inputs[i].device == info.st_dev)
			return;
		DropInput(i);
		break;
	}

	const int fd = open(path.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
	if (fd < 0)
		return;

	unsigned long events[8] = {};
	if (ioctl(fd, EVIOCGBIT(0, sizeof(events)), events) < 0) {
		close(fd);
		return;
	}

	unsigned long keys[16] = {};
	ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keys)), keys);
	unsigned long relatives[4] = {};
	ioctl(fd, EVIOCGBIT(EV_REL, sizeof(relatives)), relatives);

	const bool keyboard = HasBit(events, EV_KEY) && HasBit(keys, KEY_A) && HasBit(keys, KEY_ENTER);
	const bool pointer = HasBit(events, EV_REL) && HasBit(relatives, REL_X) && HasBit(keys, BTN_LEFT);
	if ((!keyboard && !pointer) || inputCount == static_cast<int>(sizeof(inputs) / sizeof(inputs[0]))) {
		close(fd);
		return;
	}

	inputs[inputCount++] = Input { fd, keyboard, pointer, path, info.st_dev, info.st_ino };
	std::fprintf(stderr, "gh0st: input %s: %s%s\n", path.c_str(),
	    keyboard ? "keys" : "", pointer ? " pointer" : "");
}

void Scan()
{
	scannedAt = SDL_GetTicks64();
	DIR *dir = opendir("/dev/input");
	if (dir == nullptr)
		return;
	while (const dirent *entry = readdir(dir)) {
		if (std::strncmp(entry->d_name, "event", 5) != 0)
			continue;
		AddDevice(std::string("/dev/input/") + entry->d_name);
	}
	closedir(dir);
}

void Handle(const input_event &event, const Input &input)
{
	if (event.type == EV_KEY) {
		switch (event.code) {
		case BTN_LEFT:
		case BTN_MIDDLE:
		case BTN_RIGHT:
			if (input.pointer)
				QueueButton(event.code, event.value == 1);
			return;
		case KEY_LEFTSHIFT:
		case KEY_RIGHTSHIFT:
			shift = event.value != 0;
			break;
		case KEY_CAPSLOCK:
			if (event.value == 1)
				caps = !caps;
			break;
		default:
			break;
		}
		if (!input.keys || event.value == 2)
			return;
		if (debug)
			std::fprintf(stderr, "gh0st: key %u %d\n", event.code, event.value);
		QueueKey(ScancodeOf(event.code), event.value == 1);
	} else if (event.type == EV_REL && input.pointer) {
		switch (event.code) {
		case REL_X:
			MoveCursor(static_cast<int>(event.value * sensitivity), 0);
			break;
		case REL_Y:
			MoveCursor(0, static_cast<int>(event.value * sensitivity));
			break;
		case REL_WHEEL:
			QueueWheel(event.value);
			break;
		default:
			break;
		}
	}
}

} // namespace

void Gh0stInputInit()
{
	debug = std::getenv("GH0ST_DIABLO_DEBUG") != nullptr;
	if (const char *value = std::getenv("GH0ST_DIABLO_MOUSE")) {
		const float parsed = std::strtof(value, nullptr);
		if (parsed > 0.0F && parsed < 20.0F)
			sensitivity = parsed;
	}
	Scan();
}

void Gh0stInputPump()
{
	for (int i = 0; i < inputCount; ++i) {
		input_event events[64];
		while (true) {
			const ssize_t size = read(inputs[i].fd, events, sizeof(events));
			if (size < 0 && errno != EAGAIN && errno != EINTR) {
				// The node is gone; the next scan sees it come back.
				DropInput(i);
				--i;
				break;
			}
			if (size <= 0)
				break;
			const int count = static_cast<int>(size / static_cast<ssize_t>(sizeof(input_event)));
			for (int n = 0; n < count; ++n)
				Handle(events[n], inputs[i]);
			if (size < static_cast<ssize_t>(sizeof(events)))
				break;
		}
	}

	// A mouse or a keyboard plugged in after the start joins the game.
	if (SDL_GetTicks64() - scannedAt > 2000)
		Scan();
}

} // namespace devilution
