// Mix FFmpeg audio into the SDL device owned by snd_dev_sdl.cpp. The movie
// thread decodes ahead so the audio callback never reads a file or seeks.
#include "movie_audio_state.h"
#include <SDL.h>
#include <algorithm>
#include <mutex>
#include <vector>

namespace {
std::mutex mixer;
int rate = 0, channels = 0;
SDL_AudioFormat format = 0;
}

struct MovieAudio::State::Output
{
    explicit Output(State &owner) : state(owner) {}
    static std::vector<Output *> active;
    State &state;
    SDL_AudioStream *stream = nullptr;
    int64_t played = 0;
    int volume = SDL_MIX_MAXVOLUME;
    bool playing = false;

    ~Output()
    {
        if (!stream) return;
        std::lock_guard<std::mutex> lock(mixer);
        active.erase(std::remove(active.begin(), active.end(), this), active.end());
        SDL_FreeAudioStream(stream);
    }

    void Fill()
    {
        while (!state.eof && !state.error)
        {
            {
                std::lock_guard<std::mutex> lock(mixer);
                if (SDL_AudioStreamAvailable(stream) >= Frames * BufferCount * channels * int(sizeof(int16_t)))
                    break;
            }
            float samples[Frames * FFmpegAudio::Channels];
            int frames = state.Read(samples);
            std::lock_guard<std::mutex> lock(mixer);
            if (frames && SDL_AudioStreamPut(stream, samples, frames * FFmpegAudio::Channels * sizeof(float)) < 0)
                state.error = -1;
            if (state.eof && SDL_AudioStreamFlush(stream) < 0)
                state.error = -1;
            if (!frames) break;
        }
    }
};

std::vector<MovieAudio::State::Output *> MovieAudio::State::Output::active;

bool MovieAudio::SetSDLDevice(int frequency, uint16_t deviceFormat, int deviceChannels)
{
    // The engine passes the front stereo pair for surround sound.
    if (frequency <= 0 || deviceFormat != AUDIO_S16SYS || deviceChannels < 1) return false;
    std::lock_guard<std::mutex> lock(mixer);
    deviceChannels = std::min(deviceChannels, 2);
    if (!State::Output::active.empty() && (rate != frequency || channels != deviceChannels))
        return false;
    rate = frequency;
    channels = deviceChannels;
    format = deviceFormat;
    return true;
}

bool MovieAudio::HasSDLDevice()
{
    std::lock_guard<std::mutex> lock(mixer);
    return rate != 0;
}

bool MovieAudio::MixSDL(void *buffer, int bytes)
{
    std::lock_guard<std::mutex> lock(mixer);
    bool mixed = false;
    for (auto *out : State::Output::active)
    {
        if (!out->playing) continue;
        int16_t samples[2048];
        for (int offset = 0; offset < bytes;)
        {
            int read = SDL_AudioStreamGet(out->stream, samples, std::min(bytes - offset, int(sizeof(samples))));
            if (read < 0) out->state.error = -1;
            if (read <= 0) break;
            SDL_MixAudioFormat(static_cast<Uint8 *>(buffer) + offset, reinterpret_cast<Uint8 *>(samples),
                               format, read, out->volume);
            out->played += read / (sizeof(int16_t) * channels);
            offset += read;
            mixed = true;
        }
    }
    return mixed;
}

MovieAudio::State::State() : output(new Output(*this)) {}
MovieAudio::State::~State() = default;
bool MovieAudio::State::OpenDevice()
{
    {
        std::lock_guard<std::mutex> lock(mixer);
        output->stream = SDL_NewAudioStream(AUDIO_F32SYS, FFmpegAudio::Channels, FFmpegAudio::Rate,
                                            format, channels, rate);
        if (!output->stream) { error = -1; return false; }
        Output::active.push_back(output.get());
    }
    output->Fill();
    return !error.load();
}
bool MovieAudio::State::Play(bool play)
{
    std::lock_guard<std::mutex> lock(mixer);
    output->playing = play;
    return true;
}
bool MovieAudio::State::SetVolume(float value)
{
    std::lock_guard<std::mutex> lock(mixer);
    output->volume = int(value * SDL_MIX_MAXVOLUME + 0.5f);
    return true;
}
float MovieAudio::State::Volume(float fallback) const { return fallback; }
double MovieAudio::State::SamplesPlayed() const
{
    output->Fill();
    std::lock_guard<std::mutex> lock(mixer);
    if (eof && !SDL_AudioStreamAvailable(output->stream)) return queuedFrames.load();
    return double(output->played) * FFmpegAudio::Rate / rate;
}
