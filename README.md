# AssetEngine — Binary Archives

Bibliothèque C++20 pour sauvegarder des données structurées dans un format binaire maison, les relire par ID, gérer les changements de schéma entre versions et détecter les fichiers corrompus.

---

## Build

CMake >= 3.20, compilateur C++20 (MSVC 2022, GCC 12 ou Clang 15).

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Trois cibles : `AssetEngine` (lib statique), `demo`, `UnitTests`.

```bash
cd build && ctest --output-on-failure
./build/demo
```

---

## Structure

```
AssetEngine/
├── lib/
│   ├── BinaryWriter / BinaryReader    # sérialisation bas niveau
│   ├── ArchiveFormat.h                # constantes et types du format
│   ├── ArchiveWriter / ArchiveReader  # lecture/écriture d'archives
│   ├── CRC32                          # checksum
│   ├── FileIO                         # utilitaires fichier
│   └── PlayerAdapter                  # exemple d'adapter versionné
├── src/main.cpp
└── UnitTests/
```

---

## API

### BinaryWriter / BinaryReader

```cpp
BinaryWriter w;
w.WriteInt<uint32_t>(42);
w.WriteBool(true);
w.WriteFloat(3.14f);
w.WriteDouble(2.718);
w.WriteString("hello");
w.WriteVector(std::vector<uint32_t>{ 1, 2, 3 });
w.WriteValue(myStruct);  // Serialize(BinaryWriter&, T) par ADL

BinaryReader r(w.GetBuffer());
auto n = r.ReadInt<uint32_t>();
auto s = r.ReadString();
auto v = r.ReadVector<uint32_t>();
auto t = r.ReadValue<MyStruct>();  // Deserialize(BinaryReader&, T&) par ADL
```

Les types custom s'ajoutent via ADL sans modifier le core :

```cpp
struct Vec3 { float x, y, z; };

void Serialize(BinaryWriter& w, const Vec3& v) {
    w.WriteFloat(v.x); w.WriteFloat(v.y); w.WriteFloat(v.z);
}
void Deserialize(BinaryReader& r, Vec3& v) {
    v.x = r.ReadFloat(); v.y = r.ReadFloat(); v.z = r.ReadFloat();
}
```

Toute lecture hors buffer lève `std::runtime_error`.

---

### ArchiveWriter

```cpp
ArchiveWriter writer;
writer.AddAsset(1, AssetType::Mesh,      meshBytes);   // lève si ID dupliqué
writer.AddAsset(2, AssetType::RigidBody, bodyBytes);
writer.AddAsset(3, 0xDEADBEEF,           customBytes); // type raw uint32
writer.ReplaceAsset(1, AssetType::Texture, newBytes);
writer.RemoveAsset(2);

writer.Save("scene.aset");
writer.Save("scene_v1.aset", 1); // forcer une version antérieure
std::vector<std::byte> buf = writer.Build();
```

---

### ArchiveReader

```cpp
ArchiveReader reader;
reader.Load("scene.aset"); // lève std::runtime_error si le fichier est invalide

reader.HasAsset(1);
reader.GetAssetData(1);                  // span<const byte>
reader.GetAssetType(1);
reader.GetAssetsByType(AssetType::Mesh); // vector<uint32_t>
reader.GetVersion();
```

Si le chargement échoue, le reader garde son état précédent.

---

### PlayerAdapter — versioning

```cpp
// V1 : health + mana
// V2 : health + mana + level

ArchiveWriter w;
w.AddAsset(1, 1, WritePlayerV2(player));
w.Save("archive_v2.aset");

ArchiveReader r;
r.Load("archive_v1.aset");
BinaryReader br(r.GetAssetData(1));
Player p = ReadPlayer(br, r.GetVersion());
// p.level vaut 1 (défaut V1)
```

---

## Format binaire

```
[ Header         —  20 octets ]
[ Asset Registry — 24 octets x N ]
[ Asset Data     — variable ]
[ CRC-32         —  4 octets ]
```

### Header (20 octets)

| Offset | Taille | Champ |
|--------|--------|-------|
| 0  | 4 | Magic `"ASET"` (ASCII, sans null) |
| 4  | 4 | Version (`uint32_t`, little-endian) |
| 8  | 4 | Nombre d'assets (`uint32_t`) |
| 12 | 8 | Offset du registre (`uint64_t`, toujours 20) |

Version courante : **2**. Version minimale : **1**.

### Entrée de registre (24 octets)

| Offset | Taille | Champ |
|--------|--------|-------|
| 0  | 4 | ID (`uint32_t`) |
| 4  | 4 | Type (`uint32_t`) |
| 8  | 8 | Offset des données (`uint64_t`) |
| 16 | 8 | Taille des données (`uint64_t`) |

### Types d'assets

| Valeur | Nom |
|--------|-----|
| 0 | Unknown |
| 1 | Mesh |
| 2 | Texture |
| 3 | RigidBody |
| 4 | Collider |
| 5 | PhysicsMaterial |
| 6 | Scene |

Les valeurs inconnues sont conservées en `uint32_t`.

### Encodage des primitives

Tout en **little-endian**.

| Type | Encodage |
|------|----------|
| `bool` | 1 octet : `0x00` ou `0x01` |
| `int8/uint8` | 1 octet |
| `int16/uint16` | 2 octets |
| `int32/uint32` | 4 octets |
| `int64/uint64` | 8 octets |
| `float` | 4 octets IEEE 754 via `std::bit_cast` |
| `double` | 8 octets IEEE 754 via `std::bit_cast` |
| `string` | longueur `uint32_t` + octets UTF-8 sans null |
| `vector<T>` | count `uint32_t` + éléments sérialisés |

Pas de dump mémoire brut, pas de pointeurs, pas de padding.

---

## Checksum

CRC-32 IEEE 802.3, polynôme `0xEDB88320`, implémenté dans `lib/CRC32.h` sans lib externe.

État initial `0xFFFFFFFF`, finalisé par NOT bitwise. Couvre tout le fichier sauf les 4 derniers octets (le checksum lui-même).

Vecteur de test : `"123456789"` → `0xCBF43926`.

Détecte uniquement la corruption accidentelle, pas une modification intentionnelle.

---

## Versioning

Le reader rejette toute version < 1 ou > 2. Entre les deux, les champs absents reçoivent une valeur par défaut.

| Version | Champs | Lecture |
|---------|--------|---------|
| 1 | `health`, `mana` | `level` = 1 par défaut |
| 2 | `health`, `mana`, `level` | normal |

La migration est gérée manuellement dans chaque adapter via `GetVersion()`. Un système automatique serait hors scope ici.

---

## Intégration physique

Le moteur physique du projet annuel n'est pas finalisé. Le format prévoit les types `RigidBody`, `Collider`, `PhysicsMaterial` et `Scene`. Un adapter physique suivrait le même pattern que `PlayerAdapter` : sérialisation champ par champ avec `BinaryWriter`, lecture versionnée, valeur par défaut pour les champs ajoutés.

---

## Validation

À chaque `Load` :
- taille minimale pour le header
- magic `"ASET"`
- version dans [1, 2]
- offset et taille du registre dans les bornes
- offsets/tailles de chaque entrée sans overflow
- pas de doublons d'IDs
- checksum CRC-32

Tout échec lève `std::runtime_error`, l'état précédent est conservé.

---

## Limitations

- Tout le fichier est chargé en mémoire. Pas de lazy loading.
- Pas de compression.
- Toujours little-endian, non testé sur big-endian.
- IDs sur `uint32_t`, max ~4 milliards d'assets par archive.

---

## Mesures

Méthode : `std::chrono::high_resolution_clock` autour de `Save`/`Load`, taille via `std::filesystem::file_size`, mémoire estimée à 2× la taille du fichier. Les temps incluent les I/O disque.

| Scénario | Taille | Save | Load | Mémoire temp. |
|----------|--------|------|------|---------------|
| 1 asset (Player V2) | 60 octets | ~350 µs | ~210 µs | ~120 octets |
| 100 assets (Player V2) | 3 624 octets | ~357 µs | ~1 077 µs | ~7 248 octets |

Le save est quasi identique entre les deux scénarios : le coût vient surtout de l'ouverture du fichier. Le load est 5x plus lent sur 100 assets à cause de la validation des entrées du registre.

---

## Sources

- CRC-32 : [zlib manual](https://www.zlib.net/manual.html)
- Format d'archive : [FlatBuffers Internals](https://flatbuffers.dev/internals.html)
- Versioning : [Boost.Serialization](https://www.boost.org/doc/libs/release/libs/serialization/doc/index.html)
- Google Test v1.15.2 via CMake `FetchContent`

Claude utilisé ponctuellement pour du débogage et pour reformuler certaines parties de la doc. Toutes les décisions techniques, le code et les tests ont été écrits et vérifiés par les auteurs.

---

## Division du travail

| Tâche | Auteur        |
|-------|---------------|
| BinaryWriter / BinaryReader | _Léo_         |
| ArchiveWriter | _Léo_         |
| ArchiveReader (structure, chargement, validation) | _Léo_         |
| ArchiveReader (GetAssetType, GetAssetsByType) | _Sacha_       |
| AssetType (enum) | _Sacha_       |
| CRC32 | _Sacha_       |
| PlayerAdapter + versioning | _Léo_         |
| Tests unitaires | _Sacha / Léo_ |
| Demo | _Léo_         |
| README | _Sacha / Léo_ |
