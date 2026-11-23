//
// Created by leoam on 23/11/2026.
//

#include "InventoryAdapter.h"

#include "BinaryReader.h"
#include "BinaryWriter.h"

std::vector<std::byte> WriteInventory(const Inventory &inventory)
{
    BinaryWriter writer;
    writer.WriteString(inventory.name);
    writer.WriteVector(inventory.items);
    return writer.TakeBuffer();
}

Inventory ReadInventory(BinaryReader& reader)
{
    Inventory inv;
    inv.name  = reader.ReadString();
    inv.items = reader.ReadVector<std::string>();
    return inv;
}


