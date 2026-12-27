#pragma once

// Ember Path extension for the bundled Cocos2d-x Win32 audio backend.
// OpenAL consumes little-endian PCM16 interleaved in mono or stereo frames.
#include "audio/win32/AudioDecoder.h"
#include "platform/CCFileUtils.h"
#include <cstring>

namespace cocos2d { namespace experimental {
class AudioDecoderWav final : public AudioDecoder {
    Data file_;
    size_t start_ = 0;
    uint32_t cursor_ = 0;

    static uint32_t u16(const unsigned char* p) {
        return uint32_t(p[0]) | (uint32_t(p[1]) << 8);
    }
    static uint32_t u32(const unsigned char* p) {
        return u16(p) | (u16(p + 2) << 16);
    }
public:
    bool open(const char* path) override {
        close();
        if (!path || !*path) return false;
        auto data = FileUtils::getInstance()->getDataFromFile(path);
        if (data.getSize() < 12) return false;
        const auto* bytes = data.getBytes();
        if (std::memcmp(bytes, "RIFF", 4) || std::memcmp(bytes + 8, "WAVE", 4)) return false;
        const size_t riffSize = u32(bytes + 4);
        if (riffSize < 4 || riffSize > size_t(data.getSize()) - 8) return false;
        const size_t end = 8 + riffSize;
        uint32_t channels = 0, rate = 0, length = 0;
        size_t offset = 0;
        for (size_t pos = 12; end - pos >= 8; ) {
            const auto* chunk = bytes + pos;
            const uint32_t size = u32(chunk + 4);
            pos += 8;
            if (size > end - pos) return false;
            const auto* value = bytes + pos;
            if (!std::memcmp(chunk, "fmt ", 4)) {
                if (size < 16 || u16(value) != 1 || u16(value + 14) != 16) return false;
                channels = u16(value + 2);
                rate = u32(value + 4);
                if ((channels != 1 && channels != 2) || rate < 8000 || rate > 192000 ||
                    u16(value + 12) != 2 * channels || u32(value + 8) != rate * 2 * channels)
                    return false;
            } else if (!std::memcmp(chunk, "data", 4)) {
                offset = pos;
                length = size;
            }
            pos += size;
            if (pos < end && (size & 1u)) ++pos; // RIFF chunks have word alignment.
        }
        if (!channels || !length || length % (channels * 2)) return false;
        file_ = std::move(data);
        start_ = offset;
        _channelCount = channels;
        _sampleRate = rate;
        _bytesPerFrame = channels * 2;
        _totalFrames = length / _bytesPerFrame;
        _isOpened = true;
        return true;
    }
    void close() override {
        file_.clear();
        _isOpened = false;
        start_ = cursor_ = 0;
        _totalFrames = _bytesPerFrame = _sampleRate = _channelCount = 0;
    }
    uint32_t read(uint32_t requested, char* out) override {
        if (!_isOpened || !out || cursor_ >= _totalFrames) return 0;
        const auto available = _totalFrames - cursor_;
        const auto n = requested < available ? requested : available;
        std::memcpy(out, file_.getBytes() + start_ + cursor_ * _bytesPerFrame, n * _bytesPerFrame);
        cursor_ += n;
        return n;
    }
    bool seek(uint32_t frame) override {
        if (!_isOpened || frame > _totalFrames) return false;
        cursor_ = frame;
        return true;
    }
    uint32_t tell() const override { return cursor_; }
};
}} // namespace cocos2d::experimental
