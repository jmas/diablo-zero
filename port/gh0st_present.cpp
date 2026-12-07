#include "gh0st.h"

#include <fcntl.h>
#include <linux/fb.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <SDL.h>

namespace devilution {
namespace {

constexpr const char *PanelPath = "/dev/fb_lcd";

// gh0st's panel driver: returns once the frame is on the wire, so a frame
// waits for the refresh instead of tearing. ENOTTY on M5's driver.
constexpr unsigned long Gh0stFbioPresent = _IO('F', 0xC0);

struct Panel {
	int fd = -1;
	std::uint8_t *pixels = nullptr;
	int width = 0;
	int height = 0;
	int stride = 0;
	int bpp = 0;
	int redOffset = 0;
	int greenOffset = 0;
	int blueOffset = 0;
	int redShift = 0;
	int greenShift = 0;
	int blueShift = 0;

	int sourceWidth = 0;
	int sourceHeight = 0;
	int left = 0;
	int top = 0;
	int destWidth = 0;
	int destHeight = 0;
	int columns[512];
	int rows[512];

	// Fill the panel and squash the picture, or keep 4:3 and letterbox it.
	bool fill = true;
	bool ready = false;

	// Testing without a panel: some frames written as PPM files.
	bool dumping = false;
	char dumpPath[512];
	std::uint16_t *dumpFrame = nullptr;
	int skipped = 0;
	int dumped = 0;
	int skip = 120;
	int every = 30;
};

Panel panel;

void Place(int sourceWidth, int sourceHeight)
{
	if (panel.fill) {
		panel.destWidth = panel.width;
		panel.destHeight = panel.height;
	} else {
		const int byWidth = panel.width * sourceHeight / sourceWidth;
		if (byWidth <= panel.height) {
			panel.destWidth = panel.width;
			panel.destHeight = byWidth;
		} else {
			panel.destHeight = panel.height;
			panel.destWidth = panel.height * sourceWidth / sourceHeight;
		}
	}
	panel.left = (panel.width - panel.destWidth) / 2;
	panel.top = (panel.height - panel.destHeight) / 2;
	for (int x = 0; x < panel.destWidth; ++x)
		panel.columns[x] = x * sourceWidth / panel.destWidth;
	for (int y = 0; y < panel.destHeight; ++y)
		panel.rows[y] = y * sourceHeight / panel.destHeight;
	panel.sourceWidth = sourceWidth;
	panel.sourceHeight = sourceHeight;
}

bool OpenPanel()
{
	const char *scale = std::getenv("GH0ST_DIABLO_SCALE");
	panel.fill = scale == nullptr || std::strcmp(scale, "fit") != 0;

	if (const char *dir = std::getenv("GH0ST_DIABLO_DUMP")) {
		if (const char *after = std::getenv("GH0ST_DIABLO_DUMP_AFTER"))
			panel.skip = std::atoi(after);
		if (const char *every = std::getenv("GH0ST_DIABLO_DUMP_EVERY"))
			panel.every = std::atoi(every);
		if (panel.every < 1)
			panel.every = 1;
		std::snprintf(panel.dumpPath, sizeof(panel.dumpPath), "%s/frame", dir);
		panel.dumping = true;
		std::fprintf(stderr, "gh0st: dumping frames to %s\n", dir);
	}

	panel.fd = open(PanelPath, O_RDWR | O_CLOEXEC);
	if (panel.fd < 0) {
		if (!panel.dumping) {
			std::fprintf(stderr, "gh0st: no %s: %s\n", PanelPath, std::strerror(errno));
			return false;
		}
		// A host run with a dump and no panel still scales for the dump.
		panel.redOffset = 11;
		panel.greenOffset = 5;
		panel.blueOffset = 0;
		panel.redShift = 3;
		panel.greenShift = 2;
		panel.blueShift = 3;
		panel.width = 320;
		panel.height = 170;
		panel.stride = 640;
		panel.ready = true;
		return true;
	}

	fb_var_screeninfo var {};
	fb_fix_screeninfo fix {};
	if (ioctl(panel.fd, FBIOGET_VSCREENINFO, &var) < 0
	    || ioctl(panel.fd, FBIOGET_FSCREENINFO, &fix) < 0) {
		std::fprintf(stderr, "gh0st: %s is not a framebuffer: %s\n", PanelPath, std::strerror(errno));
		return false;
	}

	panel.width = static_cast<int>(var.xres);
	panel.height = static_cast<int>(var.yres);
	panel.bpp = var.bits_per_pixel;
	panel.stride = static_cast<int>(fix.line_length);
	if (panel.bpp != 16) {
		std::fprintf(stderr, "gh0st: %s is %d bpp, 16 wanted\n", PanelPath, panel.bpp);
		return false;
	}

	panel.redOffset = static_cast<int>(var.red.offset);
	panel.greenOffset = static_cast<int>(var.green.offset);
	panel.blueOffset = static_cast<int>(var.blue.offset);
	panel.redShift = 8 - static_cast<int>(var.red.length);
	panel.greenShift = 8 - static_cast<int>(var.green.length);
	panel.blueShift = 8 - static_cast<int>(var.blue.length);

	const std::size_t size = static_cast<std::size_t>(panel.stride) * static_cast<std::size_t>(panel.height);
	panel.pixels = static_cast<std::uint8_t *>(mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, panel.fd, 0));
	if (panel.pixels == MAP_FAILED) {
		panel.pixels = nullptr;
		std::fprintf(stderr, "gh0st: cannot map %s: %s\n", PanelPath, std::strerror(errno));
		return false;
	}
	std::memset(panel.pixels, 0, size);

	panel.ready = true;
	return true;
}

inline std::uint16_t ToPanel(std::uint32_t red, std::uint32_t green, std::uint32_t blue)
{
	return static_cast<std::uint16_t>((red >> panel.redShift) << panel.redOffset
	    | (green >> panel.greenShift) << panel.greenOffset
	    | (blue >> panel.blueShift) << panel.blueOffset);
}

void DumpFrame()
{
	if (!panel.dumping || panel.dumpFrame == nullptr)
		return;
	if (panel.skipped++ < panel.skip)
		return;
	if ((panel.skipped % panel.every) != 0)
		return;

	char path[512];
	std::snprintf(path, sizeof(path), "%s-%04d.ppm", panel.dumpPath, panel.dumped);
	std::FILE *dump = std::fopen(path, "wb");
	if (dump == nullptr)
		return;
	std::fprintf(dump, "P6\n%d %d\n255\n", panel.destWidth, panel.destHeight);
	for (int y = 0; y < panel.destHeight; ++y) {
		for (int x = 0; x < panel.destWidth; ++x) {
			const std::uint16_t pixel = panel.dumpFrame[y * panel.destWidth + x];
			const unsigned char rgb[3] = {
				static_cast<unsigned char>(((pixel >> panel.redOffset) & ((1 << 5) - 1)) << 3),
				static_cast<unsigned char>(((pixel >> panel.greenOffset) & ((1 << 6) - 1)) << 2),
				static_cast<unsigned char>(((pixel >> panel.blueOffset) & ((1 << 5) - 1)) << 3),
			};
			std::fwrite(rgb, 1, sizeof(rgb), dump);
		}
	}
	std::fclose(dump);
	panel.dumped++;
}

} // namespace

void Gh0stPresent(SDL_Surface *surface)
{
	if (!panel.ready && !OpenPanel())
		return;
	if (surface == nullptr || surface->pixels == nullptr)
		return;
	if (surface->w != panel.sourceWidth || surface->h != panel.sourceHeight) {
		Place(surface->w, surface->h);
		if (panel.dumping) {
			std::free(panel.dumpFrame);
			panel.dumpFrame = static_cast<std::uint16_t *>(
			    std::malloc(static_cast<std::size_t>(panel.destWidth) * panel.destHeight * sizeof(std::uint16_t)));
		}
	}

	const SDL_PixelFormat *format = surface->format;
	const int bytesPerPixel = format->BytesPerPixel;
	const std::uint8_t *source = static_cast<const std::uint8_t *>(surface->pixels);
	std::uint16_t line[512];

	for (int y = 0; y < panel.destHeight; ++y) {
		const std::uint8_t *sourceRow = source + static_cast<std::ptrdiff_t>(panel.rows[y]) * surface->pitch;
		for (int x = 0; x < panel.destWidth; ++x) {
			const std::uint8_t *at = sourceRow + static_cast<std::ptrdiff_t>(panel.columns[x]) * bytesPerPixel;
			std::uint32_t pixel;
			if (bytesPerPixel == 4) {
				std::memcpy(&pixel, at, sizeof(pixel));
			} else if (bytesPerPixel == 3) {
				pixel = static_cast<std::uint32_t>(at[0]) | static_cast<std::uint32_t>(at[1]) << 8
				    | static_cast<std::uint32_t>(at[2]) << 16;
			} else {
				return;
			}
			const std::uint32_t red = ((pixel & format->Rmask) >> format->Rshift) << format->Rloss;
			const std::uint32_t green = ((pixel & format->Gmask) >> format->Gshift) << format->Gloss;
			const std::uint32_t blue = ((pixel & format->Bmask) >> format->Bshift) << format->Bloss;
			line[x] = ToPanel(red, green, blue);
		}

		if (panel.pixels != nullptr) {
			std::memcpy(panel.pixels + static_cast<std::ptrdiff_t>(panel.top + y) * panel.stride
			        + static_cast<std::ptrdiff_t>(panel.left) * 2,
			    line, static_cast<std::size_t>(panel.destWidth) * 2);
		}
		if (panel.dumpFrame != nullptr)
			std::memcpy(panel.dumpFrame + static_cast<std::ptrdiff_t>(y) * panel.destWidth,
			    line, static_cast<std::size_t>(panel.destWidth) * sizeof(std::uint16_t));
	}
	DumpFrame();

	if (panel.fd >= 0) {
		const std::uint64_t before = SDL_GetTicks64();
		ioctl(panel.fd, Gh0stFbioPresent);
		if (std::getenv("GH0ST_DIABLO_DEBUG") != nullptr) {
			static int count;
			static std::uint64_t total;
			total += SDL_GetTicks64() - before;
			if (++count % 30 == 0) {
				std::fprintf(stderr, "gh0st: present %d frames, %.1f ms each\n",
				    count, static_cast<double>(total) / count);
			}
		}
	}
}

} // namespace devilution
