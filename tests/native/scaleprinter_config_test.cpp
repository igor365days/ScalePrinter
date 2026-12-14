#include <cassert>
#include "../../applications/scaleprinter/scale_application_config.h"
#include "../../applications/scaleprinter/scale_profile_model.h"

using namespace scaleprinter;

int main()
{
    ScaleApplicationConfig config = defaultScaleApplicationConfig();
    assert(validateScaleApplicationConfig(config));
    assert(config.profileId == ScaleProfileId::CAS_PRII);
    assert(config.baudRate == 9600);
    assert(config.framing == ScaleFraming::CRLF_THREE_LINES_MIDDLE_WEIGHT);
    assert(config.dataBits == 8);
    assert(config.parity == ScaleParity::NONE);
    assert(config.stopBits == ScaleStopBits::ONE);
    assert(!config.flowControl);

    assert(parserForProfile(ScaleProfileId::CAS_PRII) == ParserId::PRII);
    assert(parserForProfile(ScaleProfileId::CAS_DBH) == ParserId::DBH);
    assert(parserForProfile(ScaleProfileId::CAS_DBIIE) == ParserId::DBIIE);
    assert(parserForProfile(ScaleProfileId::CAS_HDI) == ParserId::HDI);
    assert(parserForProfile(ScaleProfileId::CAS_SW) == ParserId::SW);

    config.profileId = ScaleProfileId::CAS_HDI;
    config.mode = ScaleTransmissionMode::UNKNOWN;
    config.framing = ScaleFraming::UNKNOWN;
    config.enabled = true;
    assert(!validateScaleApplicationConfig(config));
    config.enabled = false;
    assert(validateScaleApplicationConfig(config));

    config = defaultScaleApplicationConfig();
    config.mode = ScaleTransmissionMode::REQUEST;
    config.framing = ScaleFraming::PRII_REQUEST_15_BYTE;
    assert(validateScaleApplicationConfig(config));
    config.profileId = ScaleProfileId::CAS_DBH;
    assert(!validateScaleApplicationConfig(config));

    config = defaultScaleApplicationConfig();
    config.framing = ScaleFraming::CRLF_LINE;
    assert(validateScaleApplicationConfig(config));
    config.mode = ScaleTransmissionMode::CONTINUOUS;
    config.framing = ScaleFraming::CRLF_LINE;
    assert(!validateScaleApplicationConfig(config));

    ScaleProfileSet profiles = {};
    assert(makeDefaultScaleProfileSet(profiles));
    profiles.profiles[0].mode.value = ScaleTransmissionMode::CONTINUOUS;
    assert(!scaleProfileValid(profiles.profiles[0]));
    assert(!scaleProfileSetValid(profiles));

    config = defaultScaleApplicationConfig();
    config.mode = ScaleTransmissionMode::REQUEST;
    config.framing = ScaleFraming::PRII_REQUEST_15_BYTE;
    assert(validateScaleApplicationConfig(config));
    config.profileId = ScaleProfileId::CAS_DBH;
    assert(!validateScaleApplicationConfig(config));

    config = defaultScaleApplicationConfig();
    config.baudRate = 0;
    assert(!validateScaleApplicationConfig(config));

    config = defaultScaleApplicationConfig();
    config.mode = static_cast<ScaleTransmissionMode>(255);
    assert(!validateScaleApplicationConfig(config));
    config = defaultScaleApplicationConfig();
    config.framing = static_cast<ScaleFraming>(255);
    assert(!validateScaleApplicationConfig(config));
    return 0;
}
