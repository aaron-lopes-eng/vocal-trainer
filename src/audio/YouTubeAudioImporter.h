#pragma once

#include <juce_core/juce_core.h>
#include <functional>
#include <memory>
#include <atomic>

namespace vt
{

struct YouTubeImportResult
{
    bool success = false;
    juce::File audioFile;
    juce::String title;
    juce::String sourceUrl;
    juce::String errorMessage;
};

// Validates YouTube URLs and asynchronously extracts audio via yt-dlp + ffmpeg
// into %APPDATA%/VocalTrainer/songs/ so tracks are cached locally for instant reuse.
class YouTubeAudioImporter
{
public:
    YouTubeAudioImporter();
    ~YouTubeAudioImporter();

    static bool isValidYouTubeUrl(const juce::String& url);
    static juce::String extractVideoId(const juce::String& url);
    static juce::String sanitizeTitleOutput(const juce::String& rawOutput, const juce::String& fallback);
    static juce::File getSongsCacheDirectory();
    static juce::File findYtDlpExecutable();
    static juce::File findFfmpegDirectory();

    bool isBusy() const noexcept { return busy.load(std::memory_order_relaxed); }

    void importUrlAsync(const juce::String& url,
                        std::function<void(const juce::String& statusMsg)> onStatus,
                        std::function<void(const YouTubeImportResult& result)> onComplete);

    void cancelPending();

private:
    class WorkerThread;
    std::unique_ptr<WorkerThread> worker;
    std::atomic<bool> busy { false };
};

} // namespace vt
