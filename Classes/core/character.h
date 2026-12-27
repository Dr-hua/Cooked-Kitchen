#ifndef COOKED_KITCHEN_CORE_CHARACTER_H_
#define COOKED_KITCHEN_CORE_CHARACTER_H_

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "core/game_types.h"
#include "core/item.h"

namespace kitchen {

class Station;
class StationHost;

// 角色。持有位置、朝向和手上的物品。
// 移动与交互的合法性判定都放在这里，场景层只负责把按键转成调用。
//
// 角色同一时间只能持有一件物品（单手持物）。手上已有东西时，
// 取料、取成品都会被拒绝，必须先放下或交出当前物品。
class Character {
 public:
  // 手持上限：同一时间只持有一件物品。
  static constexpr int kMaxHands = 1;

  Character(int x, int y);

  int x() const { return x_; }
  int y() const { return y_; }
  Direction facing() const { return facing_; }
  void set_position(int x, int y);

  // 手上是空的。
  bool empty_handed() const { return hands_.empty(); }
  // 还能再拿一件（单持下等价于空手）。
  bool has_free_hand() const {
    return static_cast<int>(hands_.size()) < kMaxHands;
  }
  // 手上拿着几件。
  int held_count() const { return static_cast<int>(hands_.size()); }

  // 手持物品。空手返回 nullptr。
  const Item* held() const {
    return hands_.empty() ? nullptr : hands_.front().get();
  }
  // 指定槽位。单持下只有 0，越界返回 nullptr。
  const Item* held(int index) const {
    if (index < 0 || index >= static_cast<int>(hands_.size())) {
      return nullptr;
    }
    return hands_[static_cast<size_t>(index)].get();
  }

  // 手持物品的展示名，空手返回空串。
  std::string HeldName() const;
  // 手持物品的展示名（与 HeldName 一致，保留给顶栏调用）。
  std::string HandsName() const;

  // 拿起一件。手上有空位就成功，已持有时返回 false。
  bool PickUp(std::unique_ptr<Item> item);
  // 取走手持物品。空手返回 nullptr。
  std::unique_ptr<Item> Drop();
  // 取走指定槽位（单持下只有 0）。
  std::unique_ptr<Item> Drop(int index);
  // 清空手持物品，重开关卡时用。
  void DropAll();

  // 按方向移动一格。可行走性由调用方传入的判定函数决定，
  // 这样角色不依赖地图的具体表示。
  bool Move(Direction direction, const std::function<bool(int, int)>& can_enter);

  // 只改朝向不动位置。交互时自动转向目标工位用，让画面和动作对得上。
  void Turn(Direction direction) { facing_ = direction; }

  // 朝向前方一格的位置，交互时用来定位目标工位。
  void FrontPosition(int* out_x, int* out_y) const;

 private:
  int x_;
  int y_;
  Direction facing_ = Direction::kDown;
  // 单持：至多一件，下标 0。
  std::vector<std::unique_ptr<Item>> hands_;
};

}  // namespace kitchen

#endif  // COOKED_KITCHEN_CORE_CHARACTER_H_
