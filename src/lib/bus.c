#include <bus.h>
#include <cart.h>
#include <ram.h>

#include "cpu.h"

/*
    Game Boy Memory Map
    --------------------

    0000 - 3FFF : 16 KiB ROM Bank 00         // From cartridge, usually a fixed bank
    4000 - 7FFF : 16 KiB ROM Bank 01–NN      // From cartridge, switchable bank via mapper (if any)
    8000 - 9FFF : 8 KiB Video RAM (VRAM)     // In CGB mode, switchable bank 0/1
    A000 - BFFF : 8 KiB External RAM         // From cartridge, switchable bank if any
    C000 - CFFF : 4 KiB Work RAM (WRAM)
    D000 - DFFF : 4 KiB Work RAM (WRAM)      // In CGB mode, switchable bank 1–7
    E000 - FDFF : 7.5 KiB Echo RAM           // Mirror of C000–DDFF; use is prohibited
    FE00 - FE9F : 160 bytes OAM              // Object Attribute Memory (sprite attribute table)
    FEA0 - FEFF : 96 bytes Not Usable        // Nintendo prohibits use of this area
    FF00 - FF7F : 128 bytes I/O Registers
    FF80 - FFFE : 127 bytes High RAM (HRAM)
    FFFF         : 1 byte Interrupt Enable   // Interrupt Enable Register (IE)
*/

u8 bus_read(u16 address)
{
    if (address < 0x8000)
    {
        // ROM Date
        return cart_read(address);
    }
    else if (address < 0xA000) {
        //Char/Map Data
        //TODO
        printf("UNSUPPORTED bus_read(%04X)\n", address);
        NO_IMPL
    } else if (address < 0xC000) {
        //Cartridge Ram
        return cart_read(address);
    }
    else if (address < 0xE000) {
        //WRAM (Working RAM)
        return wram_read(address);
    }
    else if (address < 0xFE00) {
        //reserved echo ram...
    } else if (address < 0xFEA0) {
        //OAM
        //TODO
        printf("UNSUPPORTED bus_read(%04X)\n", address);
        NO_IMPL
    }
    else if (address < 0xFF00) {
        //reserved unused...
    }
    else if (address < 0xFF80) {
        //IO Registers
        //TODO
        printf("UNSUPPORTED bus_read(%04X)\n", address);
        //NO_IMPL
    }
    else if (address == 0xFFFF) {
        // CPU ENABLE REGISTER..
        return cpu_get_ie_register();
    }

    return hram_read(address);

}
void bus_write(u16 address, u8 value)
{
    if (address < 0x8000)
    {
        // ROM Date
        cart_write(address, 1);
        return;
    }else if (address < 0xA000) {
        //Char/Map Data
        //TODO
        printf("UNSUPPORTED bus_write(%04X)\n", address);
        NO_IMPL
    } else if (address < 0xC000) {
        //Cartridge Ram
        cart_write(address, value);
    }
    else if (address < 0xE000) {
        //WRAM (Working RAM)
        wram_write(address, value);
    }
    else if (address < 0xFE00) {
        //reserved echo ram...
        //TODO
        printf("UNSUPPORTED bus_write(%04X)\n", address);
        NO_IMPL
    }
    else if (address < 0xFEA0) {
        //OAM
        //TODO
        printf("UNSUPPORTED bus_write(%04X)\n", address);
        NO_IMPL
    } else if (address < 0xFF00) {
        //reserved unused...
    }
    else if (address < 0xFF80) {
        //IO Registers
        //TODO
        printf("UNSUPPORTED bus_write(%04X)\n", address);
        //NO_IMPL
    }
    else if (address == 0xFFFF) {
        // CPU SET ENABLE REGISTER..
        cpu_set_ie_register(value);
    }else {
        hram_write(address, value);
    }
}

void bus_write16(u16 address, u16 value)
{
    bus_write(address + 1, (value >> 8) & 0x00FF);
    bus_write(address, value & 0x00FF);
}

u16 bus_read16(u16 address)
{
    const u16 lo = bus_read(address);
    const u16 hi = bus_read(address + 1);

    return lo | (hi << 8);
}
