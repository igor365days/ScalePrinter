#include <cassert>
#include <cmath>
#include <cstring>
#include <cstdio>
#include "../../applications/scaleprinter/scale_stream_decoder.h"
#include "../../applications/scaleprinter/scale_prii_request.h"

using namespace scaleprinter;

static void feedText(ScaleStreamDecoder& decoder, const char* text,
                     ParserId parser, ScaleTransmissionMode mode,
                     ScaleFraming framing, ScaleWeightResult& result,
                     unsigned& weights) {
    for (size_t i = 0; text[i] != '\0'; ++i) {
        if (decoder.feed(static_cast<uint8_t>(text[i]), parser, mode, framing, result)
            == ScaleDecodeEvent::WEIGHT) ++weights;
    }
}

int main() {
    ScaleStreamDecoder decoder;
    ScaleWeightResult result = {};
    unsigned weights = 0;

    // Legacy ScalePrinter PR-II stable mode: three CR/LF lines;
    // the middle line carries the weight.
    feedText(decoder, "header\r\n0.400kg\r\nfooter\r\n",
             ParserId::PRII, ScaleTransmissionMode::STABLE,
             ScaleFraming::CRLF_THREE_LINES_MIDDLE_WEIGHT, result, weights);
    assert(weights == 1);
    assert(std::fabs(result.weightKg - 0.400f) < 0.0001f);
    assert(result.stable && result.status == 'S');

    // A correctly framed zero reading is rejected.
    const unsigned weightsBeforePr2Zero = weights;
    const uint32_t invalidBeforePr2Zero = decoder.invalidFrameCount();
    feedText(decoder, "header\r\n0.000kg\r\nfooter\r\n",
             ParserId::PRII, ScaleTransmissionMode::STABLE,
             ScaleFraming::CRLF_THREE_LINES_MIDDLE_WEIGHT, result, weights);
    assert(weights == weightsBeforePr2Zero);
    assert(decoder.invalidFrameCount() == invalidBeforePr2Zero + 1);
    decoder.reset();

    // A second three-line message remains independently decodable.
    feedText(decoder, "header\r\n0.500kg\r\nfooter\r\n",
             ParserId::PRII, ScaleTransmissionMode::STABLE,
             ScaleFraming::CRLF_THREE_LINES_MIDDLE_WEIGHT, result, weights);
    assert(weights == 2);
    assert(std::fabs(result.weightKg - 0.500f) < 0.0001f);

    // After an invalid three-line group, retain only the last two lines and
    // resynchronize on the next overlapping group.
    decoder.reset();
    const uint32_t invalidBeforeResync = decoder.invalidFrameCount();
    const unsigned weightsBeforeResync = weights;
    feedText(decoder, "header\r\nbad\r\nfooter\r\nheader\r\n0.700kg\r\nfooter\r\n",
             ParserId::PRII, ScaleTransmissionMode::STABLE,
             ScaleFraming::CRLF_THREE_LINES_MIDDLE_WEIGHT, result, weights);
    assert(weights == weightsBeforeResync + 1);
    assert(std::fabs(result.weightKg - 0.700f) < 0.0001f);
    assert(decoder.invalidFrameCount() == invalidBeforeResync + 3);

    // PR-II can also use an explicitly selected single-line framing.
    decoder.reset();
    feedText(decoder, "0.600kg\r\n", ParserId::PRII,
             ScaleTransmissionMode::STABLE, ScaleFraming::CRLF_LINE,
             result, weights);
    assert(weights == 4);
    assert(std::fabs(result.weightKg - 0.600f) < 0.0001f);

    // Text-stream zero readings remain ignored: no new measurement is inferred
    // from the stabilization stream when the scale does not send a zero packet.
    decoder.reset();
    const unsigned weightsBeforeZero = weights;
    const uint32_t invalidBeforeZero = decoder.invalidFrameCount();
    feedText(decoder, "0.000kg\r\n", ParserId::HDI,
             ScaleTransmissionMode::STABLE, ScaleFraming::CRLF_LINE,
             result, weights);
    assert(weights == weightsBeforeZero);
    assert(decoder.invalidFrameCount() == invalidBeforeZero + 1);
    assert(std::fabs(result.weightKg - 0.600f) < 0.0001f);

    // DB-H and DBII-E retain separate parser identities.
    decoder.reset();
    feedText(decoder, "Weight :      12.40kg\r\n",
             ParserId::DBH, ScaleTransmissionMode::STABLE,
             ScaleFraming::CRLF_LINE, result, weights);
    assert(std::fabs(result.weightKg - 12.40f) < 0.0001f);

    decoder.reset();
    feedText(decoder, "Weight :      40.00kg\r\n",
             ParserId::DBIIE, ScaleTransmissionMode::STABLE,
             ScaleFraming::CRLF_LINE, result, weights);
    assert(std::fabs(result.weightKg - 40.00f) < 0.0001f);

    decoder.reset();
    feedText(decoder, "5.000kg\r\n", ParserId::SW,
             ScaleTransmissionMode::STABLE, ScaleFraming::CRLF_LINE,
             result, weights);
    assert(std::fabs(result.weightKg - 5.000f) < 0.0001f);

    decoder.reset();
    feedText(decoder, "10.00kg\r\n", ParserId::HDI,
             ScaleTransmissionMode::STABLE, ScaleFraming::CRLF_LINE,
             result, weights);
    assert(std::fabs(result.weightKg - 10.00f) < 0.0001f);

    const uint8_t requestFrame[15] = {
        0x01, 0x02, 'S', ' ', ' ', '0', '.', '4', '0', '0',
        'k', 'g', 'u', 0x03, 0x04
    };
    assert(decoder.decodeRequestFrame(requestFrame, sizeof(requestFrame), result));
    assert(result.stable && result.status == 'S');
    assert(std::fabs(result.weightKg - 0.400f) < 0.0001f);

    const uint8_t zeroRequestFrame[15] = {
        0x01, 0x02, 'S', ' ', ' ', '0', '.', '0', '0', '0',
        'k', 'g', 'u', 0x03, 0x04
    };
    assert(decoder.decodeRequestFrame(zeroRequestFrame,
                                      sizeof(zeroRequestFrame), result));
    assert(result.stable && result.status == 'S');
    assert(std::fabs(result.weightKg) < 0.0001f);

    // The PR-II request state machine accepts a real zero frame as a new
    // measurement, but only after ACK and the explicit 0x11 request phase.
    static_assert(SCALE_PRII_REQUEST_START_COMMAND == 0x05, "CAS PR-II request start command");
    static_assert(SCALE_PRII_REQUEST_ACK == 0x06, "CAS PR-II ACK");
    static_assert(SCALE_PRII_REQUEST_WEIGHT_COMMAND == 0x11, "CAS PR-II weight command");

    ScalePRIIRequest request;
    ScaleWeightResult requested = {};
    assert(request.begin(100));
    assert(request.state() == ScaleRequestState::WAIT_ACK);
    assert(!request.feed(0x06, 101, requested));
    assert(request.state() == ScaleRequestState::SEND_REQUEST);
    request.markRequestSent(102);
    assert(request.state() == ScaleRequestState::WAIT_FRAME);
    bool completed = false;
    for (size_t i = 0; i < sizeof(zeroRequestFrame); ++i)
        completed = request.feed(zeroRequestFrame[i], 103 + i, requested) || completed;
    assert(completed);
    assert(request.state() == ScaleRequestState::COMPLETE);
    assert(requested.status == 'S' && requested.stable);
    assert(std::fabs(requested.weightKg) < 0.0001f);

    ScalePRIIRequest timeout;
    assert(timeout.begin(200));
    timeout.tick(200 + SCALE_REQUEST_TIMEOUT_MS);
    assert(timeout.state() == ScaleRequestState::TIMEOUT);
    assert(timeout.timeoutPhase() == ScaleRequestState::WAIT_ACK);


    ScalePRIIRequest frameTimeout;
    assert(frameTimeout.begin(600));
    assert(!frameTimeout.feed(0x06, 601, requested));
    frameTimeout.markRequestSent(602);
    frameTimeout.tick(602 + SCALE_REQUEST_TIMEOUT_MS);
    assert(frameTimeout.state() == ScaleRequestState::TIMEOUT);
    assert(frameTimeout.timeoutPhase() == ScaleRequestState::WAIT_FRAME);

    ScalePRIIRequest nonzeroRequest;
    ScaleWeightResult nonzeroRequested = {};
    assert(nonzeroRequest.begin(300));
    assert(!nonzeroRequest.feed(0x06, 301, nonzeroRequested));
    nonzeroRequest.markRequestSent(302);
    bool nonzeroCompleted = false;
    for (size_t i = 0; i < sizeof(requestFrame); ++i)
        nonzeroCompleted = nonzeroRequest.feed(
            requestFrame[i], 303 + i, nonzeroRequested) || nonzeroCompleted;
    assert(nonzeroCompleted);
    assert(nonzeroRequest.state() == ScaleRequestState::COMPLETE);
    assert(nonzeroRequested.stable && nonzeroRequested.status == 'S');
    assert(std::fabs(nonzeroRequested.weightKg - 0.400f) < 0.0001f);

    const uint8_t negativeRequestFrame[15] = {
        0x01, 0x02, 'S', '-', '0', '.', '0', '0', '1', ' ',
        'k', 'g', 0x71, 0x03, 0x04
    };
    ScalePRIIRequest negativeRequest;
    ScaleWeightResult negativeRequested = {};
    assert(negativeRequest.begin(350));
    assert(!negativeRequest.feed(0x06, 351, negativeRequested));
    assert(negativeRequest.state() == ScaleRequestState::SEND_REQUEST);
    negativeRequest.markRequestSent(352);
    bool negativeCompleted = false;
    for (size_t i = 0; i < sizeof(negativeRequestFrame); ++i)
        negativeCompleted = negativeRequest.feed(
            negativeRequestFrame[i], 353 + i, negativeRequested) || negativeCompleted;
    assert(negativeCompleted);
    assert(negativeRequested.status == 'S' && negativeRequested.stable);
    assert(std::fabs(negativeRequested.weightKg + 0.001f) < 0.0001f);

    ScalePRIIRequest wrappedTimeout;
    const uint32_t nearWrap = 0xFFFFFF00UL;
    assert(wrappedTimeout.begin(nearWrap));
    wrappedTimeout.tick(nearWrap + SCALE_REQUEST_TIMEOUT_MS);
    assert(wrappedTimeout.state() == ScaleRequestState::TIMEOUT);

    // A timed-out request must be re-armable for a subsequent user command.
    assert(wrappedTimeout.begin(nearWrap + SCALE_REQUEST_TIMEOUT_MS + 1));
    assert(wrappedTimeout.state() == ScaleRequestState::WAIT_ACK);

    // A malformed frame enters ERROR, but a new request must still be allowed.
    ScalePRIIRequest retryAfterError;
    ScaleWeightResult retryResult = {};
    const uint8_t malformedFrame[15] = {
        0x01, 0x02, 'S', ' ', ' ', '0', '.', '4', '0', '0',
        'k', 'g', 'u', 0x03, 0x00
    };
    assert(retryAfterError.begin(400));
    assert(!retryAfterError.feed(0x06, 401, retryResult));
    retryAfterError.markRequestSent(402);
    for (size_t i = 0; i < sizeof(malformedFrame); ++i)
        retryAfterError.feed(malformedFrame[i], 403 + i, retryResult);
    assert(retryAfterError.state() == ScaleRequestState::ERROR);
    assert(retryAfterError.begin(500));
    assert(retryAfterError.state() == ScaleRequestState::WAIT_ACK);

    const uint8_t unstableFrame[15] = {
        0x01, 0x02, 'U', ' ', ' ', '0', ',', '4', '0', '0',
        'k', 'g', 'x', 0x03, 0x04
    };
    assert(decoder.decodeRequestFrame(unstableFrame, sizeof(unstableFrame), result));
    assert(!result.stable && result.status == 'U');

    decoder.reset();
    for (size_t i = 0; i < ScaleStreamDecoder::LINE_CAPACITY; ++i) {
        decoder.feed('1', ParserId::HDI, ScaleTransmissionMode::STABLE,
                     ScaleFraming::CRLF_LINE, result);
    }
    assert(decoder.overflowCount() == 1);

    std::puts("ScalePrinter stream decoder tests: PASS");
    return 0;
}
