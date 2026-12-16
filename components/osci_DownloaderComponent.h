#pragma once

#include "osci_DownloadProgressComponent.h"

class DownloaderThread : public juce::Thread {
public:
    DownloaderThread(juce::URL url, juce::File file, juce::URL::DownloadTaskListener* listener, juce::CriticalSection& taskLock, std::unique_ptr<juce::URL::DownloadTask>& task) : juce::Thread("Downloader Thread"), url(url), file(file), listener(listener), taskLock(taskLock), task(task) {};
    
    void run() override {
        juce::CriticalSection::ScopedLockType lock(taskLock);
        task = url.downloadToFile(file, juce::URL::DownloadTaskOptions().withListener(listener));
    };

private:
    juce::URL url;
    juce::File file;
    juce::CriticalSection& taskLock;
    juce::URL::DownloadTaskListener* listener;
    std::unique_ptr<juce::URL::DownloadTask>& task;
};

class DownloaderComponent : public juce::Component, public juce::Thread, public juce::URL::DownloadTaskListener {
public:
    DownloaderComponent();
    ~DownloaderComponent() override;

    void setup(juce::URL url, juce::File file);
    void download();
    void run() override;
    void threadComplete();
    void resized() override;
    void finished(juce::URL::DownloadTask* task, bool success) override;
    void progress(juce::URL::DownloadTask* task, juce::int64 bytesDownloaded, juce::int64 totalLength) override;
    bool isDownloading() const { return task != nullptr && !task->isFinished(); }
    
    std::function<void()> onSuccessfulDownload;
    // Both called on the message thread: progress as a fraction, or -1 while the size is unknown,
    // and a download that failed (including one that never connected).
    std::function<void(double)> onProgress;
    std::function<void()> onFailedDownload;

private:
    
    juce::URL url;
    juce::File file;
    DownloadProgressComponent progress_;
    juce::CriticalSection taskLock;
    std::unique_ptr<juce::URL::DownloadTask> task;
    std::unique_ptr<DownloaderThread> downloader;
    
    bool uncompressOnFinish = false;
    // Set by the worker when it stops for the destructor, before finishing the file.
    bool interrupted = false;
    int reportedPercent = -1;
    // Made here, on the message thread: the download threads only copy it.
    juce::Component::SafePointer<DownloaderComponent> safeThis { this };

    void report(std::function<void(DownloaderComponent&)> call);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DownloaderComponent)
};
