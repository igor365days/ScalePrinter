#pragma once
#include <stdint.h>
#include "scale_stream_decoder.h"
namespace scaleprinter {
enum class ScaleRequestState : uint8_t { IDLE, WAIT_ACK, SEND_REQUEST, WAIT_FRAME, COMPLETE, TIMEOUT, ERROR };

// CAS PR-II REQUEST exchange bytes confirmed by the captured protocol:
// controller -> scale: 05; scale -> controller: 06; controller -> scale: 11.
static const uint8_t SCALE_PRII_REQUEST_START_COMMAND = 0x05;
static const uint8_t SCALE_PRII_REQUEST_ACK = 0x06;
static const uint8_t SCALE_PRII_REQUEST_WEIGHT_COMMAND = 0x11;
// Compatibility deadline copied from the legacy ScalePrinter v0.8 implementation.
static const uint32_t SCALE_REQUEST_TIMEOUT_MS = 5000;
class ScalePRIIRequest {
public:
    ScalePRIIRequest() : state_(ScaleRequestState::IDLE), phaseStartedAt_(0),
        frameLength_(0), frameStarted_(false), invalidFrameCount_(0), timeoutPhase_(ScaleRequestState::IDLE) {}
    void reset() {
        state_ = ScaleRequestState::IDLE; phaseStartedAt_ = 0;
        frameLength_ = 0; frameStarted_ = false;
        timeoutPhase_ = ScaleRequestState::IDLE;
    }
    bool begin(uint32_t now) {
        if (busy()) return false;
        state_ = ScaleRequestState::WAIT_ACK; phaseStartedAt_ = now;
        frameLength_ = 0; frameStarted_ = false;
        timeoutPhase_ = ScaleRequestState::IDLE; return true;
    }
    bool busy() const {
        return state_ == ScaleRequestState::WAIT_ACK ||
            state_ == ScaleRequestState::SEND_REQUEST ||
            state_ == ScaleRequestState::WAIT_FRAME;
    }
    void markRequestSent(uint32_t now) {
        if (state_ != ScaleRequestState::SEND_REQUEST) return;
        state_ = ScaleRequestState::WAIT_FRAME; phaseStartedAt_ = now;
        frameLength_ = 0; frameStarted_ = false;
    }
    void fail() { state_ = ScaleRequestState::ERROR; }
    void tick(uint32_t now) {
        if ((state_ == ScaleRequestState::WAIT_ACK ||
             state_ == ScaleRequestState::WAIT_FRAME) &&
            static_cast<uint32_t>(now - phaseStartedAt_) >= SCALE_REQUEST_TIMEOUT_MS) {
            timeoutPhase_ = state_;
            state_ = ScaleRequestState::TIMEOUT;
        }
    }
    bool feed(uint8_t byte, uint32_t now, ScaleWeightResult& result) {
        tick(now);
        if (state_ == ScaleRequestState::WAIT_ACK) {
            if (byte == SCALE_PRII_REQUEST_ACK) state_ = ScaleRequestState::SEND_REQUEST;
            return false;
        }
        if (state_ != ScaleRequestState::WAIT_FRAME) return false;
        if (!frameStarted_) {
            if (byte != 0x01) return false;
            frame_[0] = byte; frameLength_ = 1; frameStarted_ = true;
            return false;
        }
        if (frameLength_ >= sizeof(frame_)) {
            state_ = ScaleRequestState::ERROR; ++invalidFrameCount_; return false;
        }
        frame_[frameLength_++] = byte;
        if (frameLength_ != sizeof(frame_)) return false;
        float weightKg = 0.0f; char status = '?';
        if (!parsePRIIRequestFrame(frame_, sizeof(frame_), weightKg, status)) {
            state_ = ScaleRequestState::ERROR; ++invalidFrameCount_; return false;
        }
        result.weightKg = weightKg; result.status = status;
        result.stable = status == 'S'; state_ = ScaleRequestState::COMPLETE;
        return true;
    }
    ScaleRequestState state() const { return state_; }
    ScaleRequestState timeoutPhase() const { return timeoutPhase_; }
    uint32_t invalidFrameCount() const { return invalidFrameCount_; }
private:
    ScaleRequestState state_;
    uint32_t phaseStartedAt_;
    uint8_t frame_[15];
    uint8_t frameLength_;
    bool frameStarted_;
    uint32_t invalidFrameCount_;
    ScaleRequestState timeoutPhase_;
};
} // namespace scaleprinter
