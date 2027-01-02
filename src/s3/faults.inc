// Generic engine code descriptions for the offline viewer.
struct FaultText { uint16_t code; Label group, message; };
constexpr FaultText catalog[]={
    {0x2002,{"DPF","DPF"},{"Niska skuteczność","Low efficiency"}},
    {0x242F,{"DPF","DPF"},{"Ograniczenie przez popiół","Ash restriction"}},
    {0x244A,{"Ciśnienie DPF","DPF pressure"},{"Za mała różnica","Difference too low"}},
    {0x244B,{"Ciśnienie DPF","DPF pressure"},{"Za duża różnica","Difference too high"}},
    {0x2452,{"Czujnik DPF A","DPF sensor A"},{"Obwód ciśnienia","Pressure circuit fault"}},
    {0x2453,{"Czujnik DPF A","DPF sensor A"},{"Ciśnienie poza zakresem","Pressure range fault"}},
    {0x2454,{"Czujnik DPF A","DPF sensor A"},{"Niski sygnał ciśnienia","Low pressure signal"}},
    {0x2455,{"Czujnik DPF A","DPF sensor A"},{"Wysoki sygnał ciśnienia","High pressure signal"}},
    {0x2456,{"Czujnik DPF A","DPF sensor A"},{"Sygnał przerywany","Intermittent signal"}},
    {0x2458,{"Wypalanie DPF","DPF regen"},{"Błąd czasu wypalania","Duration fault"}},
    {0x2459,{"Wypalanie DPF","DPF regen"},{"Błąd częstotliwości","Frequency fault"}},
    {0x2463,{"Sadza DPF","DPF soot"},{"Ograniczenie przez sadzę","Soot restriction"}},
    {0x246C,{"DPF","DPF"},{"Ograniczenie mocy","Restriction limits power"}},
    {0x0544,{"Temp. spalin 1","Exhaust temp 1"},{"Obwód czujnika B1S1","Sensor circuit B1S1"}},
    {0x2031,{"Temp. spalin 2","Exhaust temp 2"},{"Obwód czujnika B1S2","Sensor circuit B1S2"}},
    {0x242A,{"Temp. spalin 3","Exhaust temp 3"},{"Obwód czujnika B1S3","Sensor circuit B1S3"}},
    {0x0400,{"EGR","EGR"},{"Błąd przepływu","Flow fault"}},
    {0x0401,{"EGR","EGR"},{"Za mały przepływ","Insufficient flow"}},
    {0x0402,{"EGR","EGR"},{"Za duży przepływ","Excessive flow"}},
    {0x0403,{"EGR","EGR"},{"Obwód sterowania","Control circuit fault"}},
    {0x0404,{"EGR","EGR"},{"Sterowanie poza zakresem","Control range fault"}},
    {0x0405,{"EGR","EGR"},{"Czujnik A, sygnał niski","Sensor A signal low"}},
    {0x0406,{"EGR","EGR"},{"Czujnik A, sygnał wysoki","Sensor A signal high"}},
    {0x0234,{"Doładowanie","Boost"},{"Za wysokie ciśnienie","Pressure too high"}},
    {0x0299,{"Doładowanie","Boost"},{"Za niskie ciśnienie","Pressure too low"}},
    {0x0100,{"Przepływomierz","Air flow"},{"Błąd obwodu MAF","MAF circuit fault"}},
    {0x0101,{"Przepływomierz","Air flow"},{"MAF poza zakresem","MAF range fault"}},
    {0x0102,{"Przepływomierz","Air flow"},{"Niski sygnał MAF","Low MAF signal"}},
    {0x0103,{"Przepływomierz","Air flow"},{"Wysoki sygnał MAF","High MAF signal"}},
    {0x0087,{"Paliwo","Fuel"},{"Niskie ciśnienie paliwa","Low rail pressure"}},
    {0x0088,{"Paliwo","Fuel"},{"Wysokie ciśnienie paliwa","High rail pressure"}},
    {0x0117,{"Temp. płynu","Coolant temp"},{"Czujnik 1, niski sygnał","Sensor 1 low signal"}},
    {0x0118,{"Temp. płynu","Coolant temp"},{"Czujnik 1, wysoki sygnał","Sensor 1 high signal"}},
    {0x0562,{"Zasilanie","Supply"},{"Za niskie napięcie","System voltage low"}},
    {0x0563,{"Zasilanie","Supply"},{"Za wysokie napięcie","System voltage high"}},
};
const FaultText* lookup(uint16_t code){
    for(const auto& item:catalog) if(item.code==code) return &item;
    return nullptr;
}
void formatCode(char (&buf)[6],uint16_t code){
    snprintf(buf,sizeof buf,"%c%04X","PCBU"[code>>14],unsigned(code&0x3fff));
}
