#include "core/level_data.h"

namespace kitchen {

bool LevelData::IsWall(int x, int y) const {
  if (x < 0 || y < 0 || y >= static_cast<int>(tiles.size())) {
    return true;
  }
  const std::string& row = tiles[y];
  if (x >= static_cast<int>(row.size())) {
    return true;
  }
  return row[x] == '#';
}

}  // namespace kitchen
