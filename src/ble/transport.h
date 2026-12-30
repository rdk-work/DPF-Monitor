// Exchange commands, readings and CSV rows with the BLE task.
#pragma once
#include "core/session.h"

namespace dpf {
void setFocus(Focus f);
struct CsvLine { bool changed; char text[192]; };
bool readCsv(CsvLine& line);
unsigned lostCsv();
void startBle(bool automaticCffb=false, Settings settings={}, bool quick=false, bool logging=false);
bool readView(View& view);
bool request(Event event);
} // namespace dpf
