const assert = require("node:assert/strict");
const fs = require("node:fs");

const source = fs.readFileSync("applications/scaleprinter/ct_application_binding.h", "utf8");
const applicationSource = fs.readFileSync("applications/scaleprinter/scaleprinter_application.h", "utf8");

// The dedicated profile-page communication/diagnostics panel was intentionally removed.
// REQUEST reading remains available from the main application page.
const profilesPage = source.slice(
  source.indexOf("inline void appScaleProfilesPage()"),
  source.indexOf("inline void appWebPage()")
);
assert.ok(profilesPage.length > 0, "scale profiles page must remain available");
assert.doesNotMatch(profilesPage, /Проверка связи с весами|profile-scale-read-button|profile-request-log/,
  "profiles page must not render the removed communication diagnostics panel");
assert.match(source, /id='scale-read-button'/,
  "main application page must retain the REQUEST read control");
assert.match(source, /action:'scale-read'/,
  "main page REQUEST control must continue using the APPLICATION action");

// Preserve the existing REQUEST protocol instrumentation and UART recovery checks.
assert.match(source, /requestDiagnostic/,
  "weight-status endpoint must continue publishing REQUEST trace data");
assert.match(applicationSource, /appendPRIIRequestDiagnostic\("TX 05 n=%d"/,
  "REQUEST trace must record the actual initial UART write count");
assert.match(applicationSource, /appendPRIIRequestDiagnostic\("TX 11 n=%d"/,
  "REQUEST trace must record the actual follow-up UART write count");
assert.match(applicationSource, /appendPRIIRequestDiagnostic\("RX %02X"/,
  "REQUEST trace must record every byte actually read");
assert.match(applicationSource, /appendPRIIRequestDiagnostic\("ACK 06"/,
  "REQUEST trace must identify a validated ACK");

const profileAction = source.slice(
  source.indexOf("inline bool scalePrinterHandleWebActionCommand"),
  source.indexOf("inline bool appHandleWebAction")
);
assert.match(profileAction, /if \(!scaleprinter::startUart\(\)\)/,
  "successful profile save must reacquire UART even when it was not ready before the edit");
assert.match(profileAction, /ApplicationLifecycleState::FAULTED,[\s\S]*?scaleprinter::ERROR_UART_ACQUIRE/,
  "UART reacquisition failure must be reported and must not return success");


const modeTransition = profileAction.slice(
  profileAction.indexOf("if (modeOnly)"),
  profileAction.indexOf("if (!scaleprinter::saveProfiles())")
);
assert.match(profileAction, /const bool modeOnly = action != nullptr && strcmp\(action, "profile-mode"\) == 0/,
  "mode-only changes must use the dedicated runtime transaction");
assert.match(modeTransition, /applySelectedProfileConfig\(\)[\s\S]*?startUart\(\)/,
  "the new mode must be applied and UART reacquired before its profile is committed");
assert.match(modeTransition, /applicationProfiles\.profiles\[[\s\S]*?previousModeProfile/,
  "failed mode activation must restore the previous in-memory profile");
assert.match(profileAction, /if \(!scaleprinter::saveProfiles\(\)\)[\s\S]*?stopUart\(\)[\s\S]*?loadProfiles\(\)[\s\S]*?applySelectedProfileConfig\(\)/,
  "failed persistence must stop the temporary mode and restore the committed profile");

assert.match(profileAction, /if \(uartWasRunning && !scaleprinter::stopUart\(\)\)[\s\S]*?const bool restored = scaleprinter::startUart\(\)/,
  "a rejected UART release must attempt to restore the previously active configuration");

process.stdout.write("Profile REQUEST UI tests: PASS\n");
