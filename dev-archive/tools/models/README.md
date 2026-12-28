# models: read the game's models, skeletons and gun textures (2026-12-28, the `/lm` reader)

Give them your own copy of the game; nothing of the game is in here. Needs Python 3.8 or newer; `textures.py` also numpy and Pillow.

- `DK_CONTENT` = the game's `Content` folder (the default is in `where.py`).
- `DK_MODELS_OUT` = where unpacked files go (default: `dk_models` in the temp folder). They are the game's files: the tools stop if
  that folder lies inside a repository.

| tool | what it answers |
| --- | --- |
| `pklist.py` | run once: which file is in which pack |
| `pkq.py <regex>` | the files whose name fits, and in how many levels |
| `ext2.py PACK+PACK name ...` | puts a file together from one level's packs, with a `.mask` of what was there |
| `mesh.py <name> ...` | pieces, points, triangles, texture area, facing |
| `bones.py <name> ...` | which points hang on which bone |
| `nodes.py <name>` | the bones: parent, place, children |
| `tree.py <file> [depth]` | every entry of a data file, for one nobody has read yet |
| `textures.py <name> ...` | a gun's colour texture as a picture |
| `xdf.py <pack> [text]` | what is in one pack |

```
python pklist.py
python pkq.py "revolver.*xmd"
python ext2.py NY1_Butcher_Common+NY1_Butcher_Precache "models\weapons\Gun_Revolver_03.xmd"
python mesh.py gun_revolver_03
```

## The model file (.xmd) `[measured]`

- "MOS DATAFILE2.0"; little-endian; u32 at byte 24 = the first entry. An entry is 48 bytes: name (24), next, child, data at, size,
  count, version.
- One EXTENDEDMODEL per detail level, the finest first: SURFACES, BOUND (the model's box and radius), CLUSTERS, SKELETON, ...
- CLUSTERS holds the pieces, in two forms: CLUSTER, or CLUSTERDATA with CLUSTERS + VERTEXBUFFERS.
- VERTEXFRAMES: (u32 1), u32 0x205, radius, own box, centre, u32, u32 count, 3 x u16 a point, 9 bytes a point (directions, not
  decoded). **The points are packed against the MODEL's box (BOUND), not the piece's own.**
- TVERTEXFRAMES: u32 count, the area, 2 x u16 a point packed against it. TRIANGLES: u32 count, 3 x u16 each.
- A pack holds only the bytes the game reads, so a file can have gaps (zeros): that is what "covered" says.
