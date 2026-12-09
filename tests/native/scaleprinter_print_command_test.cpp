#include <cassert>
#include <cstring>
#include "../../applications/scaleprinter/scaleprinter_print_command.h"

int main()
{
    scaleprinter::PrintCommandInput in = {
        "Хліб", "0.500", "Борошно, вода", "80,00", "123456",
        "Вага:", "кг.", "Склад:", "Ціна:", "Сума:", "грн."
    };
    char command[scaleprinter::PRINT_COMMAND_CAPACITY];
    char barcode[14];
    size_t length = 0;
    assert(scaleprinter::buildPrintCommand(in, command, sizeof(command), length, barcode));
    assert(length == strlen(command));
    assert(strstr(command, "^XFE:PRODUCT_NAME.ZPL^FS^FN1^FD") != nullptr);
    assert(strstr(command, "^FN3^FD") != nullptr);
    assert(strstr(command, "^FN2^FD") != nullptr);
    assert(strstr(command, "^FN4^FD") != nullptr);
    assert(strstr(command, "^FN5^FD") != nullptr);
    assert(strstr(command, "^FN6^FD") != nullptr);
    assert(strcmp(barcode, "2212345605002") == 0);
    assert(strstr(command, "40.00") != nullptr);
    assert(strstr(command, "0.500") != nullptr);
    assert(strstr(command, "0.5000") == nullptr);

    in.weightKg = "0,500";
    assert(scaleprinter::buildPrintCommand(in, command, sizeof(command), length, barcode));
    assert(strstr(command, "0.500") != nullptr);
    assert(strstr(command, "0,500") == nullptr);

    in.weightKg = "0";
    assert(scaleprinter::buildPrintCommand(in, command, sizeof(command), length, barcode));
    assert(strcmp(barcode, "2212345600007") == 0);
    in.weightKg = "1.2345";
    assert(scaleprinter::buildPrintCommand(in, command, sizeof(command), length, barcode));
    assert(strstr(command, "1.2345") != nullptr);
    assert(strcmp(barcode, "2212345612352") == 0);

    in.weightKg = "9.999";
    assert(scaleprinter::buildPrintCommand(in, command, sizeof(command), length, barcode));
    assert(strcmp(barcode, "2212345699995") == 0);
    in.weightKg = "9.9991";
    assert(!scaleprinter::buildPrintCommand(in, command, sizeof(command), length, barcode));
    in.weightKg = "10.000";
    assert(!scaleprinter::buildPrintCommand(in, command, sizeof(command), length, barcode));
    in.weightKg = "0.500";
    in.productCode = "12A456";
    assert(!scaleprinter::buildPrintCommand(in, command, sizeof(command), length, barcode));

    in.productCode = "123456";
    in.pricePerKg = "";
    assert(scaleprinter::buildPrintCommand(in, command, sizeof(command), length, barcode));
    assert(strstr(command, "\xD1\xF3\xEC\xE0: ") != nullptr);
    assert(strstr(command, "0.00 грн.") == nullptr);
    in.pricePerKg = "80,00";
    char oversizedLabel[120];
    memset(oversizedLabel, 'X', sizeof(oversizedLabel) - 1);
    oversizedLabel[sizeof(oversizedLabel) - 1] = '\0';
    in.priceLabel = oversizedLabel;
    assert(!scaleprinter::buildPrintCommand(in, command, sizeof(command), length, barcode));
    in.priceLabel = "Ціна:";
    uint32_t tenThousandthsKg = 0;
    assert(scaleprinter::parsePrintWeight("0", tenThousandthsKg) &&
           tenThousandthsKg == 0);
    assert(scaleprinter::parsePrintWeight("9,999", tenThousandthsKg) &&
           tenThousandthsKg == 99990);
    assert(scaleprinter::parsePrintWeight("9999.9999", tenThousandthsKg) &&
           tenThousandthsKg == 99999999UL);
    assert(scaleprinter::parsePrintWeight("9999,9999", tenThousandthsKg) &&
           tenThousandthsKg == 99999999UL);
    assert(!scaleprinter::parsePrintWeight("10000", tenThousandthsKg));
    assert(!scaleprinter::parsePrintWeight("9999.99999", tenThousandthsKg));
    assert(!scaleprinter::parsePrintWeight("-0.001", tenThousandthsKg));
    assert(!scaleprinter::parsePrintWeight("1.00000", tenThousandthsKg));
    // Maximum stored product name and composition must both reach the print command intact.
    char maximumName[512];
    char maximumComposition[1536];
    memset(maximumName, 'N', sizeof(maximumName) - 1);
    maximumName[sizeof(maximumName) - 1] = '\0';
    memset(maximumComposition, 'C', sizeof(maximumComposition) - 1);
    maximumComposition[sizeof(maximumComposition) - 1] = '\0';
    in.productName = maximumName;
    in.composition = maximumComposition;
    assert(scaleprinter::buildPrintCommand(in, command, sizeof(command), length, barcode));
    assert(strstr(command, maximumName) != nullptr);
    assert(strstr(command, maximumComposition) != nullptr);

    in.productName = "Unsupported: \xF0\x9F\x8D\x9E";
    assert(!scaleprinter::buildPrintCommand(in, command, sizeof(command), length, barcode));

    char small[16];
    assert(!scaleprinter::buildPrintCommand(in, small, sizeof(small), length, barcode));
    return 0;
}
