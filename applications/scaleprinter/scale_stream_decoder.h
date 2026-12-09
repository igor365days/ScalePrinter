#pragma once

#include <stddef.h>
#include <stdint.h>
#include "scale_weight_parser.h"
#include "scale_profile_catalog.h"

namespace scaleprinter {

enum class ScaleDecodeEvent : uint8_t {
    NONE,
    WEIGHT,
    INVALID_FRAME,
    LINE_OVERFLOW
};

struct ScaleWeightResult {
    float weightKg;
    char status;
    bool stable;
};

class ScaleStreamDecoder {
public:
    static const size_t LINE_CAPACITY = 96;

    ScaleStreamDecoder()
        : lineLength_(0), previousWasCr_(false), stableLineCount_(0),
          invalidFrames_(0), overflowCount_(0) {
        line_[0] = '\0';
        stableLines_[0][0] = stableLines_[1][0] = '\0';
        last_.weightKg = 0.0f;
        last_.status = '?';
        last_.stable = false;
    }

    void reset() {
        lineLength_ = 0;
        previousWasCr_ = false;
        stableLineCount_ = 0;
        line_[0] = '\0';
        stableLines_[0][0] = stableLines_[1][0] = '\0';
    }

    ScaleDecodeEvent feed(uint8_t byte, ParserId parser,
                          ScaleTransmissionMode mode, ScaleFraming framing,
                          ScaleWeightResult& result) {
        if (byte == '\r' || byte == '\n') {
            if (byte == '\n' && previousWasCr_) {
                previousWasCr_ = false;
                return ScaleDecodeEvent::NONE;
            }
            previousWasCr_ = (byte == '\r');
            if (lineLength_ == 0) return ScaleDecodeEvent::NONE;
            line_[lineLength_] = '\0';
            const ScaleDecodeEvent event = completeLine(parser, mode, framing, result);
            lineLength_ = 0;
            line_[0] = '\0';
            return event;
        }

        previousWasCr_ = false;
        if (lineLength_ >= LINE_CAPACITY - 1) {
            lineLength_ = 0;
            line_[0] = '\0';
            stableLineCount_ = 0;
            stableLines_[0][0] = stableLines_[1][0] = '\0';
            ++overflowCount_;
            return ScaleDecodeEvent::LINE_OVERFLOW;
        }
        line_[lineLength_++] = static_cast<char>(byte);
        return ScaleDecodeEvent::NONE;
    }

    bool decodeRequestFrame(const uint8_t* frame, size_t length,
                            ScaleWeightResult& result) {
        float weight = 0.0f;
        char status = '?';
        if (!parsePRIIRequestFrame(frame, length, weight, status) ||
            weight == 0.0f) {
            // Zero is a validly formatted scale value but is not an accepted
            // weighing result. Keep the previous accepted result unchanged.
            ++invalidFrames_;
            return false;
        }
        result.weightKg = weight;
        result.status = status;
        result.stable = status == 'S';
        last_ = result;
        return true;
    }

    const ScaleWeightResult& lastResult() const { return last_; }
    uint32_t invalidFrameCount() const { return invalidFrames_; }
    uint32_t overflowCount() const { return overflowCount_; }

private:
    char line_[LINE_CAPACITY];
    size_t lineLength_;
    bool previousWasCr_;
    char stableLines_[2][LINE_CAPACITY];
    uint8_t stableLineCount_;
    uint32_t invalidFrames_;
    uint32_t overflowCount_;
    ScaleWeightResult last_;

    static void copyLine(char* target, const char* source) {
        size_t i = 0;
        while (i < LINE_CAPACITY - 1 && source[i] != '\0') {
            target[i] = source[i];
            ++i;
        }
        target[i] = '\0';
    }

    static size_t lengthOf(const char* value) {
        size_t n = 0;
        while (value[n] != '\0') ++n;
        return n;
    }

    ScaleDecodeEvent completeLine(ParserId parser,
                                  ScaleTransmissionMode mode,
                                  ScaleFraming framing,
                                  ScaleWeightResult& result) {
        if (mode == ScaleTransmissionMode::UNKNOWN ||
            mode == ScaleTransmissionMode::REQUEST) {
            return ScaleDecodeEvent::NONE;
        }

        if (parser == ParserId::PRII &&
            mode == ScaleTransmissionMode::STABLE &&
            framing == ScaleFraming::CRLF_THREE_LINES_MIDDLE_WEIGHT) {
            // Legacy ScalePrinter v0.8: a PR-II stable message is a group
            // of three CR/LF lines; only the middle line contains weight.
            if (stableLineCount_ < 2) {
                copyLine(stableLines_[stableLineCount_], line_);
                ++stableLineCount_;
                return ScaleDecodeEvent::NONE;
            }

            float weight = 0.0f;
            if (parserPRII(stableLines_[1], lengthOf(stableLines_[1]), weight) &&
                weight != 0.0f) {
                result.weightKg = weight;
                result.status = 'S';
                result.stable = true;
                last_ = result;
                stableLineCount_ = 0;
                stableLines_[0][0] = stableLines_[1][0] = '\0';
                return ScaleDecodeEvent::WEIGHT;
            }

            // Invalid and zero-weight groups are not accepted. Keep the
            // last two lines for overlapping three-line resynchronization.
            ++invalidFrames_;
            copyLine(stableLines_[0], stableLines_[1]);
            copyLine(stableLines_[1], line_);
            return ScaleDecodeEvent::INVALID_FRAME;
        }

        if (framing != ScaleFraming::CRLF_LINE) return ScaleDecodeEvent::NONE;

        float weight = 0.0f;
        if (!parseWeight(parser, line_, lineLength_, weight) ||
            weight == 0.0f) {
            ++invalidFrames_;
            return ScaleDecodeEvent::INVALID_FRAME;
        }
        result.weightKg = weight;
        result.status = 'S';
        result.stable = (mode == ScaleTransmissionMode::STABLE);
        last_ = result;
        return ScaleDecodeEvent::WEIGHT;
    }
};

} // namespace scaleprinter
