#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <xaudio2.h>
#include <process.h>
#include "movie_audio_state.h"

struct MovieAudio::State::Output : IXAudio2VoiceCallback, IXAudio2EngineCallback
{
    State &state;
    IXAudio2 *engine = nullptr;
    IXAudio2MasteringVoice *master = nullptr;
    IXAudio2SourceVoice *voice = nullptr;
    HANDLE wake = nullptr, worker = nullptr;
    std::atomic<bool> closing{false};
    bool registered = false, com = false;
    float buffers[BufferCount][Frames * FFmpegAudio::Channels];
    int next = 0;

    explicit Output(State &s) : state(s) {}
    ~Output()
    {
        if (worker)
        {
            closing.store(true);
            SetEvent(wake);
            WaitForSingleObject(worker, INFINITE);
            CloseHandle(worker);
        }
        if (voice) voice->DestroyVoice();
        if (registered) engine->UnregisterForCallbacks(this);
        if (master) master->DestroyVoice();
        if (engine) engine->Release();
        if (wake) CloseHandle(wake);
        if (com) CoUninitialize();
    }

    // Keep file I/O and decoding off XAudio2's real-time mixer thread.
    void STDMETHODCALLTYPE OnBufferEnd(void *) override { SetEvent(wake); }
    void STDMETHODCALLTYPE OnVoiceError(void *, HRESULT hr) override { state.error.store(hr); }
    void STDMETHODCALLTYPE OnCriticalError(HRESULT hr) override { state.error.store(hr); }
    void STDMETHODCALLTYPE OnVoiceProcessingPassStart(UINT32) override {}
    void STDMETHODCALLTYPE OnVoiceProcessingPassEnd() override {}
    void STDMETHODCALLTYPE OnStreamEnd() override {}
    void STDMETHODCALLTYPE OnBufferStart(void *) override {}
    void STDMETHODCALLTYPE OnLoopEnd(void *) override {}
    void STDMETHODCALLTYPE OnProcessingPassStart() override {}
    void STDMETHODCALLTYPE OnProcessingPassEnd() override {}

    bool Check(HRESULT hr)
    {
        if (FAILED(hr)) state.error.store(hr);
        return SUCCEEDED(hr);
    }
    void Fill()
    {
        // The voice consumes buffers in submission order. A wakeup can cover
        // several completions, so refill all free slots each time.
        while (!closing.load() && !state.error.load() && !state.eof.load())
        {
            XAUDIO2_VOICE_STATE status = {};
            voice->GetState(&status, XAUDIO2_VOICE_NOSAMPLESPLAYED);
            if (status.BuffersQueued >= BufferCount) break;
            int frames = state.Read(buffers[next]);
            if (!frames) break;
            XAUDIO2_BUFFER buffer = {};
            buffer.pAudioData = reinterpret_cast<const BYTE *>(buffers[next]);
            buffer.AudioBytes = frames * FFmpegAudio::Channels * sizeof(float);
            // XAUDIO2_END_OF_STREAM would reset SamplesPlayed before the video tail.
            if (!Check(voice->SubmitSourceBuffer(&buffer))) break;
            next = (next + 1) % BufferCount;
        }
    }
    static unsigned __stdcall Run(void *context)
    {
        auto &out = *static_cast<Output *>(context);
        while (!out.closing.load() && !out.state.eof.load() && !out.state.error.load())
        {
            if (WaitForSingleObject(out.wake, INFINITE) != WAIT_OBJECT_0) break;
            out.Fill();
        }
        return 0;
    }
};

MovieAudio::State::State() : output(new Output(*this)) {}
MovieAudio::State::~State() = default;
bool MovieAudio::State::OpenDevice()
{
    auto &out = *output;
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    out.com = SUCCEEDED(hr);
    if (hr != RPC_E_CHANGED_MODE && !out.Check(hr)) return false;
    if (!out.Check(XAudio2Create(&out.engine)) ||
        !out.Check(out.engine->RegisterForCallbacks(&out))) return false;
    out.registered = true;
    if (!out.Check(out.engine->CreateMasteringVoice(&out.master))) return false;
    out.wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!out.wake) return out.Check(HRESULT_FROM_WIN32(GetLastError()));
    WAVEFORMATEX format = {};
    format.wFormatTag = WAVE_FORMAT_IEEE_FLOAT;
    format.nChannels = FFmpegAudio::Channels;
    format.nSamplesPerSec = FFmpegAudio::Rate;
    format.wBitsPerSample = 32;
    format.nBlockAlign = format.nChannels * sizeof(float);
    format.nAvgBytesPerSec = format.nSamplesPerSec * format.nBlockAlign;
    if (!out.Check(out.engine->CreateSourceVoice(&out.voice, &format, 0,
                                                XAUDIO2_DEFAULT_FREQ_RATIO, &out))) return false;
    out.Fill();
    if (error.load()) return false;
    if (!eof.load())
    {
        out.worker = reinterpret_cast<HANDLE>(_beginthreadex(nullptr, 0, Output::Run, &out, 0, nullptr));
        if (!out.worker) return out.Check(E_FAIL);
    }
    return true;
}
bool MovieAudio::State::Play(bool play)
{
    return output->Check(play ? output->voice->Start() : output->voice->Stop());
}
bool MovieAudio::State::SetVolume(float volume)
{
    return !output->voice || output->Check(output->voice->SetVolume(volume));
}
float MovieAudio::State::Volume(float fallback) const
{
    if (output->voice) output->voice->GetVolume(&fallback);
    return fallback;
}
double MovieAudio::State::SamplesPlayed() const
{
    XAUDIO2_VOICE_STATE status = {};
    output->voice->GetState(&status);
    return static_cast<double>(status.SamplesPlayed);
}
