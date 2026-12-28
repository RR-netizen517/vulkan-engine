#pragma once

#include <atomic>
#include <cstdint>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "src/core/voice/SpeechSynthesisProvider.hpp"
#include "src/core/voice/SpeechSynthesisRequest.hpp"
#include "src/core/voice/SpeechSynthesisResult.hpp"

// Provider registry, audio cache and asynchronous synthesis queue. `submit()`
// never blocks the render/simulation thread; callers poll or wait for jobs.
// Identical requests hit the on-disk WAV + timing metadata cache.
class SpeechSynthesisService {
public:
    SpeechSynthesisService();
    ~SpeechSynthesisService();

    SpeechSynthesisService(const SpeechSynthesisService&) = delete;
    SpeechSynthesisService& operator=(const SpeechSynthesisService&) = delete;

    void registerProvider(std::shared_ptr<SpeechSynthesisProvider> provider);
    void setDefaultProvider(const std::string& name);
    std::string defaultProvider() const;
    std::vector<std::string> providerNames() const;
    std::shared_ptr<SpeechSynthesisProvider> provider(
        const std::string& name) const;

    void setCacheDirectory(const std::string& directory);
    const std::string& cacheDirectory() const { return cacheDirectory_; }
    std::string cacheKey(const SpeechSynthesisRequest& request) const;
    size_t cacheEntryCount() const;
    void clearCache();

    bool synthesizeSync(const SpeechSynthesisRequest& request,
                        SpeechSynthesisResult& result,
                        std::string* error = nullptr);

    uint64_t submit(const SpeechSynthesisRequest& request);
    bool poll(uint64_t jobId, SpeechSynthesisResult& result,
              std::string& error, bool& finished);
    bool wait(uint64_t jobId, SpeechSynthesisResult& result,
              std::string& error);
    void cancel(uint64_t jobId);
    void cancelAll();
    size_t pendingJobCount() const;

    uint64_t cacheHits() const { return cacheHits_.load(); }
    uint64_t cacheMisses() const { return cacheMisses_.load(); }
    uint64_t synthesisCount() const { return synthesisCount_.load(); }

private:
    struct Job {
        std::future<SpeechSynthesisResult> future;
        std::atomic<bool> cancelled{false};
        std::atomic<bool> done{false};
        std::string error;
    };

    mutable std::mutex mutex_;
    mutable std::mutex cacheMutex_;
    std::map<std::string, std::shared_ptr<SpeechSynthesisProvider>> providers_;
    std::string defaultProvider_ = "builtin";
    std::string cacheDirectory_;
    std::map<uint64_t, std::shared_ptr<Job>> jobs_;
    uint64_t nextJobId_ = 1;
    std::atomic<uint64_t> cacheHits_{0};
    std::atomic<uint64_t> cacheMisses_{0};
    std::atomic<uint64_t> synthesisCount_{0};
};
