#pragma once

/**
 * @file gh0st.h
 * @brief The CardputerZero's screen and keys, for DevilutionX.
 *
 * The panel is a 320x170 framebuffer and the keyboard is an evdev node.
 * DevilutionX keeps its 640x480 screen; this file scales every frame onto
 * the panel and turns the device's keys and mice into SDL events.
 */

struct SDL_Surface;

namespace devilution {

/** Opens the device's keyboard and mice. */
void Gh0stInputInit();

/** Presents one 640x480 frame on the panel. */
void Gh0stPresent(SDL_Surface *surface);

/** Queues the keys and mice that moved since the last call. */
void Gh0stInputPump();

} // namespace devilution
