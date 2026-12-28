#include <AudioToolbox/AudioToolbox.h>
#include "movie_audio_state.h"

struct MovieAudio::State::Output
{
    AudioQueueRef queue = nullptr;
    ~Output()
    {
        if (queue) AudioQueueDispose(queue, true);
    }
    static void Fill(void *context, AudioQueueRef queue, AudioQueueBufferRef buffer)
    {
        auto &s = *static_cast<State *>(context);
        int frames = s.Read(static_cast<float *>(buffer->mAudioData));
        if (!frames) return;
        buffer->mAudioDataByteSize = frames * FFmpegAudio::Channels * sizeof(float);
        OSStatus status = AudioQueueEnqueueBuffer(queue, buffer, 0, nullptr);
        if (status) s.error.store(status);
    }
};

MovieAudio::State::State() : output(new Output) {}
MovieAudio::State::~State() = default;
bool MovieAudio::State::OpenDevice()
{
    AudioStreamBasicDescription format = {};
    format.mSampleRate = FFmpegAudio::Rate;
    format.mFormatID = kAudioFormatLinearPCM;
    format.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
    format.mBytesPerPacket = format.mBytesPerFrame = sizeof(float) * FFmpegAudio::Channels;
    format.mFramesPerPacket = 1;
    format.mChannelsPerFrame = FFmpegAudio::Channels;
    format.mBitsPerChannel = 32;
    OSStatus status = AudioQueueNewOutput(&format, Output::Fill, this, nullptr, nullptr, 0, &output->queue);
    if (status) { error.store(status); return false; }
    for (int i = 0; i < BufferCount; ++i)
    {
        AudioQueueBufferRef buffer = nullptr;
        status = AudioQueueAllocateBuffer(output->queue, Frames * format.mBytesPerFrame, &buffer);
        if (status) { error.store(status); return false; }
        Output::Fill(this, output->queue, buffer);
        if (error.load()) return false;
    }
    return true;
}
bool MovieAudio::State::Play(bool play)
{
    OSStatus status = play ? AudioQueueStart(output->queue, nullptr) : AudioQueuePause(output->queue);
    if (status) error.store(status);
    return status == 0;
}
bool MovieAudio::State::SetVolume(float volume)
{
    if (!output->queue) return true;
    OSStatus status = AudioQueueSetParameter(output->queue, kAudioQueueParam_Volume, volume);
    if (status) error.store(status);
    return status == 0;
}
float MovieAudio::State::Volume(float fallback) const
{
    if (output->queue) AudioQueueGetParameter(output->queue, kAudioQueueParam_Volume, &fallback);
    return fallback;
}
double MovieAudio::State::SamplesPlayed() const
{
    AudioTimeStamp timestamp = {};
    if (AudioQueueGetCurrentTime(output->queue, nullptr, &timestamp, nullptr) == 0 &&
        (timestamp.mFlags & kAudioTimeStampSampleTimeValid))
        return timestamp.mSampleTime < 0 ? 0.0 : timestamp.mSampleTime;
    return -1;
}
