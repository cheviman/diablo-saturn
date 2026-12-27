/**
 *    Name:         still.h
 *    Description:  A still picture before the game: the ChevimanPorts splash, on the screen while the disc is read, and the notice
 *                  that the 4 MB cartridge is missing. They use none of the cartridge.
 *    Version:      0.1.0
 *    Created:      27-12-2026
 *    Author:       Sebastian Toyos
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

/* Reads one of tools/packstill.py's files through the heap and shows it, from black. False without the file, and nothing shown.
 * `fire`: with the burning logo over it, 250 KB that go to `room`, memory of the cartridge's, or to the heap when that is NULL. */
bool still_show(const char *name, bool fire, uint8_t *room);

/* Waits for the next field, and has the fire burn. */
void still_step(void);

/* Once it has been two seconds whole on the screen, takes it to black and leaves the VDP2's memory free. With none shown, nothing. */
void still_leave(void);
