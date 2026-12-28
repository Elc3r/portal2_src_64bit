#ifndef MOVIE_AUDIO_STATE_H
#define MOVIE_AUDIO_STATE_H
#include "movie_audio.h"
#include "ffmpeg_audio.h"
#include <atomic>

struct MovieAudio::State
{
    static constexpr int BufferCount = 3;
    static constexpr int Frames = 4096;
    FFmpegAudio decoder;
    std::atomic<int> error{0};
    std::atomic<int64_t> queuedFrames{0};
    std::atomic<bool> eof{false};
    bool started = false, paused = false;
    double origin = 0, wallStart = 0, pausedClock = 0;
    mutable double lastClock = 0;

    // Platform output is destroyed first, while all callback data is valid.
    struct Output;
    std::unique_ptr<Output> output;
    State();
    ~State();
    int Read(float *samples);
    bool OpenDevice();
    bool Play(bool play);
    bool SetVolume(float volume);
    float Volume(float fallback) const;
    double SamplesPlayed() const;
};
#endif
