#include "movie_audio_state.h"
#include <algorithm>
#include <chrono>
#include <cmath>

namespace {
double Now()
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
}
int MovieAudio::State::Read(float *samples)
{
    int frames = decoder.Read(samples, Frames);
    if (decoder.Failed()) { error.store(-1); return 0; }
    queuedFrames.fetch_add(frames);
    eof.store(decoder.Ended());
    return frames;
}
MovieAudio::MovieAudio() = default;
MovieAudio::~MovieAudio() = default;
void MovieAudio::Close()
{
    state.reset();
    filename.clear();
    data.reset();
}
bool MovieAudio::Open(const char *path, double seconds, FFmpegMovieData bytes)
{
    Close();
    state.reset(new State);
    if (!path || !*path || !state->decoder.Open(path, bytes) ||
        (seconds != 0 && !state->decoder.Seek(seconds)))
    { state->error.store(-2); return false; }
    filename = path;
    data = std::move(bytes);
    State &s = *state;
    s.origin = s.lastClock = s.pausedClock = seconds;
    return s.OpenDevice() && SetVolume(volume);
}
bool MovieAudio::Start()
{
    if (!state || Failed()) return false;
    State &s = *state;
    if (s.started) return s.paused ? Resume() : true;
    if (s.queuedFrames.load() && !s.Play(true)) return false;
    s.started = true;
    s.wallStart = Now();
    return true;
}
bool MovieAudio::Pause()
{
    if (!state) return true;
    State &s = *state;
    if (!s.started || s.paused) return !Failed();
    double current = Clock();
    if (s.queuedFrames.load() && !s.Play(false)) return false;
    s.paused = true;
    s.pausedClock = current;
    return true;
}
bool MovieAudio::Resume()
{
    if (!state) return false;
    State &s = *state;
    if (!s.started) return Start();
    if (!s.paused) return !Failed();
    if (s.queuedFrames.load() && !s.Play(true)) return false;
    s.wallStart = Now() - (s.pausedClock - s.origin);
    s.paused = false;
    return true;
}
bool MovieAudio::Seek(double seconds)
{
    if (!state || filename.empty()) return false;
    MovieAudio replacement;
    replacement.volume = volume;
    if (!replacement.Open(filename.c_str(), seconds, data)) return false;
    if (state->paused)
        replacement.state->started = replacement.state->paused = true;
    else if (state->started && !replacement.Start())
        return false;
    state = std::move(replacement.state);
    return true;
}
bool MovieAudio::SetVolume(float value)
{
    volume = std::isfinite(value) ? std::max(0.0f, std::min(value, 1.0f)) : 0;
    return !state || state->SetVolume(volume);
}
float MovieAudio::Volume() const
{
    return state ? state->Volume(volume) : volume;
}
double MovieAudio::Clock() const
{
    if (!state) return 0;
    State &s = *state;
    if (!s.started) return s.origin;
    if (s.paused) return s.pausedClock;
    double wall = Now() - s.wallStart;
    double samples = s.SamplesPlayed();
    double clock = s.origin + wall;
    if (samples >= 0)
    {
        clock = s.origin + samples / FFmpegAudio::Rate;
        // Let video continue after the audio tail; its last frame may be later.
        double duration = double(s.queuedFrames.load()) / FFmpegAudio::Rate;
        if (s.eof.load() && wall >= duration && samples + 1 >= s.queuedFrames.load())
            clock = std::max(clock, s.origin + wall);
    }
    s.lastClock = std::max(s.lastClock, clock);
    return s.lastClock;
}
bool MovieAudio::Failed() const { return Error() != 0; }
bool MovieAudio::Finished() const
{
    if (!state) return false;
    // The SDL output refills its queue when the playback clock is polled.
    double clock = Clock();
    return state->eof.load() && clock >= state->origin + double(state->queuedFrames.load()) / FFmpegAudio::Rate;
}
int MovieAudio::Error() const { return state ? state->error.load() : 0; }
