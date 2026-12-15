#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include "../../applications/scaleprinter/scale_weight_parser.h"

using scaleprinter::parsePRIIRequestFrame;
using scaleprinter::ParserId;
using scaleprinter::parseWeight;

static void expect(ParserId parser, const char* line, float expected)
{
    float actual = -999.0f;
    assert(parseWeight(parser, line, std::strlen(line), actual));
    assert(std::fabs(actual - expected) < 0.0001f);
}

static void reject(ParserId parser, const char* line)
{
    float actual = 123.0f;
    assert(!parseWeight(parser, line, std::strlen(line), actual));
    assert(actual == 123.0f);
}

int main()
{
    expect(ParserId::PRII, "  0.400kg", 0.400f);
    expect(ParserId::PRII, "1.200kg\r", 1.200f);
    expect(ParserId::DBH, "Weight :      10.00kg", 10.0f);
    expect(ParserId::DBIIE, "Weight :      40.00kg", 40.0f);
    expect(ParserId::HDI, "40.00kg", 40.0f);
    expect(ParserId::SW, " 5.000kg", 5.0f);
    expect(ParserId::PRII, "-0.250kg", -0.250f);

    reject(ParserId::PRII, "0/ kg");
    reject(ParserId::PRII, "kg");
    reject(ParserId::PRII, "1.2.3kg");
    reject(ParserId::DBH, "Weight : 10.00");
    reject(ParserId::DBIIE, "Weight: 10.00kg");
    reject(ParserId::HDI, "Weight : 10.00kg");
    reject(ParserId::SW, "abc kg");

    const uint8_t stableFrame[15] = {
        0x01, 0x02, 'S', ' ', ' ', '0', '.', '4', '0', '0',
        'k', 'g', 'u', 0x03, 0x04
    };
    float requestWeight = -1.0f;
    char requestStatus = '?';
    assert(parsePRIIRequestFrame(stableFrame, sizeof(stableFrame),
                                 requestWeight, requestStatus));
    assert(std::fabs(requestWeight - 0.400f) < 0.0001f);
    assert(requestStatus == 'S');

    const uint8_t unstableCommaFrame[15] = {
        0x01, 0x02, 'U', ' ', ' ', '0', ',', '4', '0', '0',
        'k', 'g', 'x', 0x03, 0x04
    };
    assert(parsePRIIRequestFrame(unstableCommaFrame, sizeof(unstableCommaFrame),
                                 requestWeight, requestStatus));
    assert(std::fabs(requestWeight - 0.400f) < 0.0001f);
    assert(requestStatus == 'U');

    uint8_t invalidFrame[15];
    std::memcpy(invalidFrame, stableFrame, sizeof(invalidFrame));
    invalidFrame[3] = '-';
    requestWeight = 123.0f;
    requestStatus = '?';
    assert(!parsePRIIRequestFrame(invalidFrame, sizeof(invalidFrame),
                                  requestWeight, requestStatus));
    assert(requestWeight == 123.0f && requestStatus == '?');

    const uint8_t negativeFrame[15] = {
        0x01, 0x02, 'S', '-', '0', '.', '0', '0', '1', ' ',
        'k', 'g', 0x71, 0x03, 0x04
    };
    requestWeight = 0.0f;
    requestStatus = '?';
    assert(parsePRIIRequestFrame(negativeFrame, sizeof(negativeFrame),
                                 requestWeight, requestStatus));
    assert(std::fabs(requestWeight + 0.001f) < 0.0001f);
    assert(requestStatus == 'S');

    std::memcpy(invalidFrame, stableFrame, sizeof(invalidFrame));
    invalidFrame[3] = ' ';
    invalidFrame[4] = '-';
    requestWeight = 123.0f;
    requestStatus = '?';
    assert(!parsePRIIRequestFrame(invalidFrame, sizeof(invalidFrame),
                                  requestWeight, requestStatus));
    assert(requestWeight == 123.0f && requestStatus == '?');

    std::memcpy(invalidFrame, stableFrame, sizeof(invalidFrame));
    invalidFrame[13] = 0x00;
    assert(!parsePRIIRequestFrame(invalidFrame, sizeof(invalidFrame),
                                  requestWeight, requestStatus));
    assert(requestWeight == 123.0f && requestStatus == '?');
    assert(!parsePRIIRequestFrame(stableFrame, 14, requestWeight, requestStatus));
    assert(!parsePRIIRequestFrame(nullptr, sizeof(stableFrame),
                                  requestWeight, requestStatus));

    std::puts("ScalePrinter parser tests: PASS");
    return 0;
}
