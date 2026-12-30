# Lyra: music on a 286

A music player for Windows 3.1 in standard mode on an 80286 without a coprocessor, that goes on in the background.

| | |
|---|---|
| made here, for the Sound Blaster | MOD (4 to 32 channels), S3M (samples), WAV (PCM of 8 to 32 bits, IMA ADPCM) |
| for the AdLib | MID, RMI, MUS (Doom), IMF and WLF (id Software), CMF (Creative), DRO (DOSBox), VGM (YM3812, YM3526) |
| lists | M3U |

**State:** runs in Windows 3.1 in an emulator (with a Sound Blaster 2.0 and an AdLib), also in an early 3.1. Not tried on the
board yet, nor dropping files on the window or the mouse anywhere. Not read: S3M with AdLib instruments, XM, IT, VGZ, MP3.

| Key | | Key | |
|---|---|---|---|
| Space | play, pause | Left, Right | 10 seconds back, ahead |
| Esc, S | stop | +, - | volume |
| N, P | next, previous (or back to the start) | R, Z | repeat the list, shuffle |
| Enter | play the one that is marked | Del | take it off the list |
| Ctrl+O | open | Ctrl+A, Ctrl+S | add to the list, save it |

Opening one file lists all the music of its directory; several files, only those. A file or a list can also be given as
a parameter; if Lyra runs already, that one takes it. *File, Open music from File Manager with Lyra* makes File Manager open
music with it (not WAV, which Windows opens with Sound Recorder). It speaks English; *Help, En español* changes it to Spanish.
All this is remembered in `LYRA.INI`, in the directory of Windows.

MOD, S3M and WAV need the driver of the sound card: Control Panel, Drivers, *Creative Labs Sound Blaster 1.5* (port 220, interrupt 7
on this board). The AdLib is played directly, and needs none.

## How it works

- **The sound** is mixed at 22050 Hz, 8 bits, mono; what is lost in going to 8 bits is carried to the next sample. 3.7 seconds of it
  wait in the driver, so that Windows may be busy with something else. If the computer cannot do a song, it goes on at 11025 Hz.
  Estimates for the board, of its whole time: a MOD of 16 channels 18%, a WAV of 22050 Hz 29%, and 16% for the bars; an ADPCM of 44100 Hz in
  stereo is too much.
- **Pause** is a stop and the same buffers sent again: with `waveOutPause` the driver of the Sound Blaster may switch itself off.
- **AdLib music** is made into a list of registers and times when it is opened (`opl.c`, `synth.c`), and an interrupt every
  5 ms (`adlib.c`) writes it: it does not notice what Windows does. Going to another place is reading the list until there.
- **MIDI**: nine voices, instruments of two when there is a voice free. The instruments (`gm.op2`) are those of
  [Freedoom](https://github.com/freedoom/freedoom), made by `bank.py` from its files.
  Files made for Windows 3.1, as its own `CANYON.MID`, have the song twice: channels 1 to 10 for large synthesizers, 13 to 16 for small
  ones as the AdLib. Of these only 13 to 16 are played, with the drums of 16. They are known by their notes (11 and 12 are empty, and
  13 to 16 repeat what 1 to 10 play), not by the channels alone: ordinary songs use those as well.
- **The bars** of what is mixed are a transform of 128 points in 16 bits (`bars.c`); those of the AdLib show the notes.
- The hot loops are 286 assembly (`hot.asm`); next to each call, under `#ifdef HOST`, is the same thing in C.

## Building

As [Iris](../iris/README.md): `make lyra WATCOM=/directory/of/open-watcom` makes `build/lyra/LYRA.EXE`, and `make card` puts it on the
card as `C:\LYRA\LYRA.EXE`. `LYRA.TXT` has the licences and goes with the program.

## Tests

- `test/all.sh`: the players on this computer. MOD and S3M against libopenmpt, tick by tick: each effect alone, and
  songs of random notes and effects (one in five of those differs somewhere: old players have many habits); WAV against the
  sound it was made from; the notes, pitches and times that reach the AdLib from each kind of file; damaged files with
  the checks of memory of gcc on.
- `test/test16.py LYRA.EXE LYRA.map HOST FILE...`: the 286 code of the program itself, in an emulated 286 in protected mode, makes
  the same sound and the same list for the AdLib as the build for this computer. HOST and the files are made by `all.sh DIR`; the map is in
  `build/lyra-obj`. With `-p`, an estimate of the time it takes on the board.
- `../vm`: Windows itself, in QEMU, with its sound recorded and compared: no sample missing in a whole song.

## Licence of the instruments

`gm.op2` comes from Freedoom, and has its licence; the rest is GPL-3.0-or-later, as the project.

> Copyright (C) 2001-2027
> Contributors to the Freedoom project.  All rights reserved.
>
> Redistribution and use in source and binary forms, with or without
> modification, are permitted provided that the following conditions are
> met:
>
>   * Redistributions of source code must retain the above copyright
>     notice, this list of conditions and the following disclaimer.
>   * Redistributions in binary form must reproduce the above copyright
>     notice, this list of conditions and the following disclaimer in the
>     documentation and/or other materials provided with the distribution.
>   * Neither the name of the Freedoom project nor the names of its
>     contributors may be used to endorse or promote products derived from
>     this software without specific prior written permission.
>
> THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS
> IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED
> TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
> PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER
> OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
> EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
> PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
> PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
> LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
> NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
> SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
