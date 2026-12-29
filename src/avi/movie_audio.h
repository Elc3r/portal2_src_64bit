#ifndef MOVIE_AUDIO_H
#define MOVIE_AUDIO_H
#include <memory>
#include "ffmpeg_input.h"
#include <string>

// The movie owner controls playback. Each output stops its decoder callbacks
// before releasing the state, including when seeking to a replacement stream.
class MovieAudio
{
public:
    MovieAudio();
    ~MovieAudio();
    bool Open(const char *filename, double seconds = 0, FFmpegMovieData data = nullptr);
    void Close();
    bool Start();
    bool Pause();
    bool Resume();
    bool Seek(double seconds);
    bool SetVolume(float volume);
    float Volume() const;
    double Clock() const;
    bool Failed() const;
    bool Finished() const;
    int Error() const;
#ifdef LINUX
    static bool SetSDLDevice(int frequency, uint16_t format, int channels);
    static bool HasSDLDevice();
    static bool MixSDL(void *buffer, int bytes);
#endif
private:
    struct State;
    std::unique_ptr<State> state;
    std::string filename;
    FFmpegMovieData data;
    float volume = 1;
};
#endif
