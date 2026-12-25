#pragma once
#include <windows.h>
#include <ddraw.h>

// HD cutscenes: the game keeps playing its own Bink movie (sound, timing, skipping, subtitles); only the picture
// is replaced by the same frame of data\hdmovies\*.mp4, which the launcher made on this PC. No HD file, or any
// problem with it: the original picture is shown. Display only, nothing in the game depends on it.
void initHdMovie(bool enabled);

// Called for every surface blit: returns the HD picture to use instead of `source`, or `source` itself.
IDirectDrawSurface7* hdMovieSource(IDirectDrawSurface7* source);
// The HD picture could not be drawn: back to the original for the rest of this movie.
void hdMovieBlitFailed(HRESULT hr);
