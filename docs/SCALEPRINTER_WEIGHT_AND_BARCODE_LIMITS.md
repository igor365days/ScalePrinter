# ScalePrinter weight range and barcode constraint

## Weight input

The APPLICATION manual-weight parser accepts decimal kilograms from `0` through
`9999.9999`, with up to four fractional digits. A comma or period may be used
as the decimal separator. Values are represented internally by an unsigned
32-bit integer scaled by 10,000 units per kilogram; no floating-point
conversion is used for manual input parsing.

## Printing limit

Printing remains restricted to `0.0000–9.9990 kg` (inclusive). Any weight
greater than `9.9990 kg` is rejected before a printer command is generated.
This is an intentional compatibility restriction, not the maximum supported
weight of the application.

## Legacy EAN-13

The existing barcode data layout is preserved:

`22` + six-digit product code + four-digit weight in grams + EAN-13 check digit.

The four weight digits can represent at most 9999 grams. The print guard
therefore prevents weights above 9.999 kg from being printed with a truncated,
wrapped, or otherwise misleading barcode. For permitted weights, conversion
to integer grams retains the legacy nearest-gram rounding rule.

## Regression coverage

Native tests cover:
- parsing the full manual input range through `9999.9999`;
- rejection of values above `9999.9999`, excess fractional digits and signs;
- printing at the inclusive `9.999` kg boundary;
- rejection beginning at `9.9991` kg;
- unchanged EAN-13 check digit and label weight formatting.
