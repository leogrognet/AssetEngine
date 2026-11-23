#include <cstdio>
#include <cstdint>
#include <vector>
#include <chrono>
#include <filesystem>

#include "ArchiveReader.h"
#include "ArchiveWriter.h"
#include "BinaryReader.h"
#include "BinaryWriter.h"
#include "InventoryAdapter.h"


struct Player { int32_t health; int32_t mana; int32_t level; };

std::vector<std::byte> WritePlayer(const Player& player)   // format v2
{
    BinaryWriter writer;
    writer.WriteValue(player.health);
    writer.WriteValue(player.mana);
    writer.WriteValue(player.level);
    return writer.TakeBuffer();
}

Player ReadPlayer(BinaryReader& reader, uint32_t version)
{
    Player player;
    player.health = reader.ReadInt<int32_t>();
    player.mana   = reader.ReadInt<int32_t>();
    player.level  = (version >= 2) ? reader.ReadInt<int32_t>() : 1;   // valeur par défaut pour la v1
    return player;
}

int main()
{
    constexpr uint32_t PLAYER_ID   = 7;
    constexpr uint32_t TYPE_PLAYER = 1;

    const Player original{100, 42, 5};
    std::printf("Joueur ecrit : health = %d, mana = %d, level = %d\n", original.health, original.mana, original.level);


    ArchiveWriter writer;
    writer.AddAsset(PLAYER_ID, TYPE_PLAYER, WritePlayer(original));

    auto t0 = std::chrono::high_resolution_clock::now();
    writer.Save("player.aset");
    auto t1 = std::chrono::high_resolution_clock::now();
    std::printf("player.aset ecrit\n");

    ArchiveReader archive;
    auto t2 = std::chrono::high_resolution_clock::now();
    archive.Load("player.aset");
    auto t3 = std::chrono::high_resolution_clock::now();

    auto bytes = archive.GetAssetData(PLAYER_ID);
    std::printf("L'asset %u contient %zu octets\n", PLAYER_ID, bytes.size());

    BinaryReader reader(bytes);
    const Player loaded = ReadPlayer(reader, archive.GetVersion());
    std::printf("Joueur lu    : health = %d, mana = %d, level = %d\n", loaded.health, loaded.mana, loaded.level);

    const bool same = loaded.health == original.health && loaded.mana == original.mana
               && loaded.level == original.level;
    std::printf(same ? "OK : le joueur relu est identique\n"
                     : "ECHEC : le joueur relu est different\n");

    const auto save_us    = std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();
    const auto load_us    = std::chrono::duration_cast<std::chrono::microseconds>(t3 - t2).count();
    const auto file_bytes = std::filesystem::file_size("player.aset");
    std::printf("\n[1 asset] taille=%zu  save=%lld us  load=%lld us\n",
        static_cast<std::size_t>(file_bytes), save_us, load_us);

    // 6. Meme chose avec 100 assets
    constexpr uint32_t N = 100;
    ArchiveWriter bigWriter;
    for (uint32_t i = 0; i < N; ++i)
    {
        const Player p{ static_cast<int32_t>(i), static_cast<int32_t>(i * 2), static_cast<int32_t>(i % 10) };
        bigWriter.AddAsset(i, TYPE_PLAYER, WritePlayer(p));
    }

    auto t4 = std::chrono::high_resolution_clock::now();
    bigWriter.Save("players_100.aset");
    auto t5 = std::chrono::high_resolution_clock::now();

    ArchiveReader bigArchive;
    auto t6 = std::chrono::high_resolution_clock::now();
    bigArchive.Load("players_100.aset");
    auto t7 = std::chrono::high_resolution_clock::now();

    const auto save_us2    = std::chrono::duration_cast<std::chrono::microseconds>(t5 - t4).count();
    const auto load_us2    = std::chrono::duration_cast<std::chrono::microseconds>(t7 - t6).count();
    const auto file_bytes2 = std::filesystem::file_size("players_100.aset");
    std::printf("[%u assets] taille=%zu  save=%lld us  load=%lld us\n",
        N, static_cast<std::size_t>(file_bytes2), save_us2, load_us2);

    const Inventory inv{ "Sac de depart", { "Epee en bois", "Potion de soin" } };
    ArchiveWriter invWriter;
    invWriter.AddAsset(1, AssetType::Unknown, WriteInventory(inv));
    invWriter.Save("inventory.aset");

    ArchiveReader invArchive;
    invArchive.Load("inventory.aset");
    BinaryReader invReader(invArchive.GetAssetData(1));
    const Inventory loadedInv = ReadInventory(invReader);
    std::printf("Inventaire : %s (%zu items)\n", loadedInv.name.c_str(), loadedInv.items.size());

    return same ? 0 : 1;
}