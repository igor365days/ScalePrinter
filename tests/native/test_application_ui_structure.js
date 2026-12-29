const assert = require("node:assert/strict");
const fs = require("node:fs");

const source = fs.readFileSync("applications/scaleprinter/ct_application_binding.h", "utf8");
const settingsStart = source.indexOf("inline void appSettingsPage()");
const settingsEnd = source.indexOf("inline void appScaleProfilesPage()", settingsStart);
const profilesStart = source.indexOf("inline void appScaleProfilesPage()");
const mainStart = source.indexOf("inline void appWebPage()", profilesStart);
const handlersStart = source.indexOf("static void handleScalePrinterProductsPage", mainStart);
assert.ok(settingsStart >= 0 && settingsEnd > settingsStart);
assert.ok(profilesStart >= 0 && mainStart > profilesStart);
assert.ok(handlersStart > mainStart);
assert.doesNotMatch(source, /appTemplateBuilderPage|handleScalePrinterTemplateBuilderPage|\/templates\/builder/,\n  "legacy standalone-ZPL builder must be removed from the TAR-only application");

const settings = source.slice(settingsStart, settingsEnd);
const profiles = source.slice(profilesStart, mainStart);
const main = source.slice(mainStart, handlersStart);

assert.ok(settings.includes('commonLocalizationTranslate("scaleprinter.page.products")'),
  "goods settings heading must use shared compact profile-title typography");
assert.ok(settings.includes('commonLocalizationTranslate("scaleprinter.page.templates")'),
  "label-template settings heading must use shared compact typography");
assert.ok(settings.includes('commonLocalizationTranslate("scaleprinter.page.profiles")'),
  "scale-profile settings heading must use shared compact typography");
assert.doesNotMatch(settings, /<h2>/,
  "settings cards must not use browser-default oversized H2 headings");

assert.match(settings, /href='\/scale-profiles'/,
  "profile management must be reachable from Settings");
assert.doesNotMatch(main, /href='\/scale-profiles'/,
  "main page must not expose a profile-management link");

const requiredSections = [
  'commonLocalizationTranslate("scaleprinter.section.selected_scale")',
  'commonLocalizationTranslate("scaleprinter.section.template")',
  'commonLocalizationTranslate("scaleprinter.section.product")',
  'commonLocalizationTranslate("scaleprinter.section.weight_print")'
];
let previous = -1;
for (const label of requiredSections) {
  const index = main.indexOf(label);
  assert.ok(index > previous, "main page sections must exist in the required order: " + label);
  previous = index;
}
assert.equal((main.match(/<section class='profile-card'>/g) || []).length, 4,
  "main page must contain exactly four content sections");
assert.doesNotMatch(main, /Диагностика последовательного интерфейса|Device ID:|Wi-Fi:/,
  "system diagnostics must not be rendered on the main application page");

assert.ok(profiles.indexOf('commonLocalizationTranslate("scaleprinter.profile.selected")') < profiles.indexOf('commonLocalizationTranslate("scaleprinter.profile.list")'),
  "selected profile summary must precede the profile list");
assert.match(profiles, /grid-template-columns:repeat\(2,minmax\(0,1fr\)\)[\s\S]*?html\.writeEscaped\(selected->manufacturer\)[\s\S]*?html\.writeEscaped\(selected->model\)/,
  "selected manufacturer and model must share one two-column row");
assert.ok(profiles.includes('commonLocalizationTranslate("scaleprinter.profile.mode")') && profiles.includes("<select id='profile-mode'"),
  "operating mode must be shown once as an editable field in the selected scale section");
assert.ok(profiles.includes('commonLocalizationTranslate("scaleprinter.profile.list")') && profiles.includes("style='margin:8px 0 6px'"),
  "profile list heading must use the compact profile-title size");
assert.ok(profiles.includes("style='padding:7px 9px'"),
  "profile list cards must use compact vertical padding");
assert.match(profiles, /profile-card selected/,
  "selected profile must have a visual highlight");
assert.match(profiles, /commonLocalizationTranslate\("scaleprinter.catalog.selected"\)/,
  "selected marker must be on the left side of the profile row");
assert.match(profiles, /commonLocalizationTranslate\("scaleprinter.profile.delete"\)/,
  "delete action must remain on the right side of the profile row");
assert.doesNotMatch(profiles, /ID: |Скорость:|Скорость UART|Data bits|Parity|Stop bits|Flow control/,
  "UART parameters, IDs and baud-rate details must not be shown in the profile UI");
for (const field of ["parser", "baud", "data", "parity", "stop", "flow", "framing"]) {
  assert.doesNotMatch(profiles, new RegExp("type='hidden'[^>]*name='" + field + "'"),
    "profile editor must not submit hidden protocol parameters: " + field);
}
assert.ok(profiles.includes("send('profile-mode',edit.dataset.profileId+'|'+mode.value)"),
  "profile editor must submit only the selected profile ID and operating mode");
assert.match(profiles, /commonLocalizationTranslate\("scaleprinter\.profile\.mode"\)/,
  "operating mode remains editable");


const catalogStart = source.indexOf("inline void appCatalogPage(bool products)");
assert.ok(catalogStart >= 0,
  "catalog page renderer must be present");
const catalog = source.slice(catalogStart);
assert.ok(catalog.includes("<div class='profile-title'>"),
  "template upload section heading must use shared compact profile-title typography");
assert.ok(catalog.includes('commonLocalizationTranslate("scaleprinter.template.storage_title")'),
  "template storage section heading must use shared compact profile-title typography");
assert.doesNotMatch(catalog, /<h2>/,
  "catalog/template section headings must not use browser-default oversized H2 headings");
assert.match(catalog, /if \(!products\) \{[\s\S]*?scaleprinter\.template\.storage_clear_help[\s\S]*?<\/section>";\s*\}\s*html \+= "<div id='catalog-list'>/,
  "template storage markup must be wholly conditional and close before the product list");


assert.ok(catalog.includes("#catalog-list{display:block;width:100%;max-width:700px;min-width:0;margin:0 auto;box-sizing:border-box;overflow:hidden}"),
  "catalog list must stay centered and bounded to the application column");


process.stdout.write("Application UI structure tests: PASS\n");
