#include "YouTubeAudioImporter.h"
#include "../model/Localization.h"

namespace vt
{

namespace
{
juce::File searchPathForBinary(const juce::String& exeName)
{
    // 0. Portable bundle folders next to the executable: <exeDir>/tools/ and <exeDir>/
    const auto exeDir = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
    auto bundledTools = exeDir.getChildFile("tools").getChildFile(exeName);
    if (bundledTools.existsAsFile())
        return bundledTools;

    auto besideExe = exeDir.getChildFile(exeName);
    if (besideExe.existsAsFile())
        return besideExe;

    // 1. App-local tools folder: %APPDATA%/VocalTrainer/tools/
    auto appTools = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                        .getChildFile("VocalTrainer")
                        .getChildFile("tools")
                        .getChildFile(exeName);
    if (appTools.existsAsFile())
        return appTools;

    // 2. WinGet user links & packages folders: %LOCALAPPDATA%/Microsoft/WinGet/
    auto localAppData = juce::SystemStats::getEnvironmentVariable("LOCALAPPDATA", {});
    if (localAppData.isNotEmpty())
    {
        auto wingetRoot = juce::File(localAppData).getChildFile("Microsoft").getChildFile("WinGet");
        auto wingetLink = wingetRoot.getChildFile("Links").getChildFile(exeName);
        if (wingetLink.existsAsFile())
            return wingetLink;

        auto packagesDir = wingetRoot.getChildFile("Packages");
        if (packagesDir.isDirectory())
        {
            for (const auto& entry : juce::RangedDirectoryIterator(packagesDir, false, "*", juce::File::findDirectories))
            {
                auto direct = entry.getFile().getChildFile(exeName);
                if (direct.existsAsFile())
                    return direct;
                auto inBin = entry.getFile().getChildFile("bin").getChildFile(exeName);
                if (inBin.existsAsFile())
                    return inBin;
            }
        }
    }

    // 3. Scan PATH entries
    const auto pathEnv = juce::SystemStats::getEnvironmentVariable("PATH", {});
    juce::StringArray dirs;
    dirs.addTokens(pathEnv, ";", "\"");
    for (const auto& d : dirs)
    {
        auto candidate = juce::File(d.trim()).getChildFile(exeName);
        if (candidate.existsAsFile())
            return candidate;
    }

    return {};
}
} // namespace

class YouTubeAudioImporter::WorkerThread final : public juce::Thread
{
public:
    WorkerThread(YouTubeAudioImporter& ownerRef,
                 juce::String targetUrl,
                 std::function<void(const juce::String&)> statusCb,
                 std::function<void(const YouTubeImportResult&)> completeCb)
        : juce::Thread("YouTubeAudioImportWorker"),
          owner(ownerRef),
          url(std::move(targetUrl)),
          onStatus(std::move(statusCb)),
          onComplete(std::move(completeCb))
    {
    }

    void run() override
    {
        YouTubeImportResult res;
        res.sourceUrl = url;

        auto notifyStatus = [&](const juce::String& msg)
        {
            if (onStatus)
                onStatus(msg);
        };

        auto finish = [&](const YouTubeImportResult& r)
        {
            owner.busy.store(false, std::memory_order_relaxed);
            if (onComplete)
                onComplete(r);
        };

        const auto videoId = YouTubeAudioImporter::extractVideoId(url);
        if (videoId.isEmpty())
        {
            res.errorMessage = tr("yt.invalidUrl");
            finish(res);
            return;
        }

        const auto cacheDir = YouTubeAudioImporter::getSongsCacheDirectory();
        if (!cacheDir.exists())
            cacheDir.createDirectory();

        // Check local cache first (.flac, .wav, .mp3)
        for (const char* ext : { ".flac", ".wav", ".mp3" })
        {
            auto cached = cacheDir.getChildFile("yt_" + videoId + ext);
            if (cached.existsAsFile() && cached.getSize() > 4096)
            {
                auto metaFile = cacheDir.getChildFile("yt_" + videoId + ".title.txt");
                juce::String cachedTitle = metaFile.existsAsFile() ? metaFile.loadFileAsString().trim() : juce::String();

                // Self-heal any previously cached title that accidentally captured a yt-dlp WARNING line
                if (cachedTitle.isEmpty() || cachedTitle.startsWithIgnoreCase("WARNING:") || cachedTitle.startsWithIgnoreCase("ERROR:"))
                {
                    const auto ytDlp = YouTubeAudioImporter::findYtDlpExecutable();
                    if (ytDlp.existsAsFile())
                    {
                        juce::ChildProcess titleProc;
                        juce::StringArray args;
                        args.add(ytDlp.getFullPathName());
                        args.add("--no-playlist");
                        args.add("--no-warnings");
                        args.add("--print");
                        args.add("title");
                        args.add(url);
                        if (titleProc.start(args))
                        {
                            const auto out = titleProc.readAllProcessOutput();
                            titleProc.waitForProcessToFinish(15000);
                            if (titleProc.getExitCode() == 0)
                            {
                                cachedTitle = YouTubeAudioImporter::sanitizeTitleOutput(out, "YouTube " + videoId);
                                metaFile.replaceWithText(cachedTitle);
                            }
                        }
                    }
                }

                res.success = true;
                res.audioFile = cached;
                res.title = cachedTitle.isNotEmpty() ? cachedTitle : ("YouTube " + videoId);
                notifyStatus(tr("yt.loadedCache"));
                finish(res);
                return;
            }
        }

        const auto ytDlp = YouTubeAudioImporter::findYtDlpExecutable();
        if (!ytDlp.existsAsFile())
        {
            res.errorMessage = tr("yt.missingYtDlp");
            finish(res);
            return;
        }

        notifyStatus(tr("yt.fetchingInfo"));

        // 1. Fetch video title cleanly (suppressing stderr warnings)
        juce::String videoTitle = "YouTube " + videoId;
        {
            juce::ChildProcess titleProc;
            juce::StringArray args;
            args.add(ytDlp.getFullPathName());
            args.add("--no-playlist");
            args.add("--no-warnings");
            args.add("--print");
            args.add("title");
            args.add(url);
            if (titleProc.start(args))
            {
                const auto out = titleProc.readAllProcessOutput();
                titleProc.waitForProcessToFinish(15000);
                if (titleProc.getExitCode() == 0)
                    videoTitle = YouTubeAudioImporter::sanitizeTitleOutput(out, videoTitle);
            }
        }

        if (threadShouldExit())
        {
            res.errorMessage = tr("yt.cancelled");
            finish(res);
            return;
        }

        notifyStatus(tr("yt.downloading") + " " + videoTitle + "...");

        // 2. Download & extract lossless FLAC (native JUCE FlacAudioFormat, compact & crisp)
        const auto outputTemplate = cacheDir.getChildFile("yt_" + videoId + ".%(ext)s").getFullPathName();
        const auto ffmpegDir = YouTubeAudioImporter::findFfmpegDirectory();

        juce::ChildProcess dlProc;
        juce::StringArray dlArgs;
        dlArgs.add(ytDlp.getFullPathName());
        dlArgs.add("--no-playlist");
        dlArgs.add("-x");
        dlArgs.add("--audio-format");
        dlArgs.add("flac");
        if (ffmpegDir.isDirectory())
        {
            dlArgs.add("--ffmpeg-location");
            dlArgs.add(ffmpegDir.getFullPathName());
        }
        dlArgs.add("-o");
        dlArgs.add(outputTemplate);
        dlArgs.add(url);

        if (!dlProc.start(dlArgs))
        {
            res.errorMessage = tr("yt.launchFailed");
            finish(res);
            return;
        }

        juce::String combinedOut;
        while (dlProc.isRunning())
        {
            if (threadShouldExit())
            {
                dlProc.kill();
                res.errorMessage = tr("yt.cancelled");
                finish(res);
                return;
            }
            char buf[512];
            const int n = dlProc.readProcessOutput(buf, sizeof(buf) - 1);
            if (n > 0)
            {
                buf[n] = '\0';
                combinedOut += juce::String::fromUTF8(buf);
            }
            else
            {
                juce::Thread::sleep(80);
            }
        }

        combinedOut += dlProc.readAllProcessOutput();
        const int exitCode = dlProc.getExitCode();

        auto outFile = cacheDir.getChildFile("yt_" + videoId + ".flac");
        if (!outFile.existsAsFile())
            outFile = cacheDir.getChildFile("yt_" + videoId + ".wav");
        if (!outFile.existsAsFile())
            outFile = cacheDir.getChildFile("yt_" + videoId + ".mp3");

        if (exitCode == 0 && outFile.existsAsFile() && outFile.getSize() > 4096)
        {
            cacheDir.getChildFile("yt_" + videoId + ".title.txt").replaceWithText(videoTitle);
            res.success = true;
            res.audioFile = outFile;
            res.title = videoTitle;
        }
        else
        {
            res.errorMessage = tr("yt.downloadFailed") + " " + combinedOut.fromLastOccurrenceOf("ERROR:", false, true).trim().substring(0, 180);
        }

        finish(res);
    }

private:
    YouTubeAudioImporter& owner;
    juce::String url;
    std::function<void(const juce::String&)> onStatus;
    std::function<void(const YouTubeImportResult&)> onComplete;
};

YouTubeAudioImporter::YouTubeAudioImporter() = default;

YouTubeAudioImporter::~YouTubeAudioImporter()
{
    cancelPending();
}

bool YouTubeAudioImporter::isValidYouTubeUrl(const juce::String& url)
{
    return extractVideoId(url).isNotEmpty();
}

juce::String YouTubeAudioImporter::sanitizeTitleOutput(const juce::String& rawOutput, const juce::String& fallback)
{
    juce::StringArray lines;
    lines.addLines(rawOutput);
    for (int i = lines.size() - 1; i >= 0; --i)
    {
        const auto line = lines[i].trim();
        if (line.isEmpty())
            continue;
        if (line.startsWithIgnoreCase("WARNING:")
            || line.startsWithIgnoreCase("ERROR:")
            || line.startsWithIgnoreCase("Deprecated"))
            continue;
        return line;
    }
    return fallback;
}

juce::String YouTubeAudioImporter::extractVideoId(const juce::String& rawUrl)
{
    auto u = rawUrl.trim();
    if (u.isEmpty())
        return {};

    // Reject non-URLs or non-YouTube domains
    const auto lower = u.toLowerCase();
    const bool isYt = lower.contains("youtube.com/") || lower.contains("youtu.be/");
    if (!isYt)
        return {};

    juce::String id;
    if (lower.contains("youtu.be/"))
    {
        id = u.fromFirstOccurrenceOf("youtu.be/", false, true);
    }
    else if (lower.contains("v="))
    {
        id = u.fromFirstOccurrenceOf("v=", false, true);
    }
    else if (lower.contains("/shorts/"))
    {
        id = u.fromFirstOccurrenceOf("/shorts/", false, true);
    }
    else if (lower.contains("/embed/"))
    {
        id = u.fromFirstOccurrenceOf("/embed/", false, true);
    }

    // Trim query/fragment/trailing slash
    id = id.upToFirstOccurrenceOf("&", false, false)
           .upToFirstOccurrenceOf("?", false, false)
           .upToFirstOccurrenceOf("#", false, false)
           .upToFirstOccurrenceOf("/", false, false)
           .trim();

    // Standard YouTube video IDs are 11 URL-safe characters
    if (id.length() < 8 || id.length() > 16)
        return {};

    for (int i = 0; i < id.length(); ++i)
    {
        const auto ch = id[i];
        const bool ok = juce::CharacterFunctions::isLetterOrDigit(ch) || ch == '-' || ch == '_';
        if (!ok)
            return {};
    }

    return id;
}

juce::File YouTubeAudioImporter::getSongsCacheDirectory()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("VocalTrainer")
        .getChildFile("songs");
}

juce::File YouTubeAudioImporter::findYtDlpExecutable()
{
    return searchPathForBinary("yt-dlp.exe");
}

juce::File YouTubeAudioImporter::findFfmpegDirectory()
{
    auto ff = searchPathForBinary("ffmpeg.exe");
    return ff.existsAsFile() ? ff.getParentDirectory() : juce::File();
}

void YouTubeAudioImporter::importUrlAsync(const juce::String& url,
                                          std::function<void(const juce::String&)> onStatus,
                                          std::function<void(const YouTubeImportResult&)> onComplete)
{
    cancelPending();
    busy.store(true, std::memory_order_relaxed);
    worker = std::make_unique<WorkerThread>(*this, url, std::move(onStatus), std::move(onComplete));
    worker->startThread();
}

void YouTubeAudioImporter::cancelPending()
{
    if (worker != nullptr)
    {
        worker->stopThread(3000);
        worker.reset();
    }
    busy.store(false, std::memory_order_relaxed);
}

} // namespace vt
