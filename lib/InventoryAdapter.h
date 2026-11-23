#pragma once
#include <cstddef>
#include <string>
#include <vector>

#include "BinaryReader.h"

struct Inventory
{
    std::string name;
    std::vector<std::string> items;
};

std::vector<std::byte> WriteInventory(const Inventory& inventory);
Inventory ReadInventory(BinaryReader& reader);

