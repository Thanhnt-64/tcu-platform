#include "UdsValidation.h"
#include <cassert>
#include <iostream>
using namespace tcu::ada;
int main() {
    const std::map<std::uint16_t, std::size_t> catalog{{0xf190, 17}, {0x0100, 2}, {0xf1a0, 4092}};
    const UdsBytes request{0x22, 0xf1, 0x90};
    UdsBytes vin{0x62, 0xf1, 0x90};
    vin.insert(vin.end(), 17, 'A');
    assert(ValidateResponse(request, vin, catalog).kind == ResponseKind::Positive);
    vin[2] = 0x91;
    assert(ValidateResponse(request, vin, catalog).kind == ResponseKind::Invalid);
    vin[2] = 0x90;
    vin.pop_back();
    assert(ValidateResponse(request, vin, catalog).kind == ResponseKind::Invalid);
    assert(ValidateResponse(request, {0x7f, 0x22, 0x78}, catalog).kind == ResponseKind::Pending);
    assert(ValidateResponse(request, {0x7f, 0x22, 0x31}, catalog).kind == ResponseKind::Negative);
    assert(ValidateResponse(request, {0x7f, 0x19, 0x31}, catalog).kind == ResponseKind::Invalid);
    assert(ValidateResponse(request, {0x7f, 0x22, 0x78, 0}, catalog).kind == ResponseKind::Invalid);
    UdsBytes long_response{0x62, 0xf1, 0xa0};
    long_response.resize(4095, 0xa5);
    assert(ValidateResponse({0x22, 0xf1, 0xa0}, long_response, catalog).kind ==
           ResponseKind::Positive);
    assert(ValidateResponse({0x19, 1, 0xff}, {0x59, 1, 9, 1, 0, 3}, catalog).kind ==
           ResponseKind::Positive);
    assert(ValidateResponse({0x19, 2, 0xff}, {0x59, 2, 9, 1}, catalog).kind ==
           ResponseKind::Invalid);
    assert(ValidateResponse({0x19, 3}, {0x59, 3, 1, 2, 3, 1}, catalog).kind ==
           ResponseKind::Positive);
    assert(ValidateResponse({0x10, 3}, {0x50, 3, 0, 50, 1, 0xf4}, catalog).kind ==
           ResponseKind::Positive);
    assert(ValidateResponse({0x11, 1}, {0x51, 1}, catalog).kind == ResponseKind::Positive);
    std::cout << "PASS ADA positive/negative/pending/invalid UDS response vectors\n";
}
