#include <cassert>
#include <cmath>
#include <cstring>
#include <cstdio>
#include "../../applications/scaleprinter/scale_stream_decoder.h"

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

    // Zero readings are syntactically valid but must not become accepted
    // weight events or replace the last accepted result.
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
    const uint32_t invalidBeforeZeroRequest = decoder.invalidFrameCount();
    assert(!decoder.decodeRequestFrame(zeroRequestFrame,
                                       sizeof(zeroRequestFrame), result));
    assert(decoder.invalidFrameCount() == invalidBeforeZeroRequest + 1);
    assert(std::fabs(result.weightKg - 0.400f) < 0.0001f);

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
