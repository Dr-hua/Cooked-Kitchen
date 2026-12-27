#include "core/character.h"

#include "core/station.h"

namespace kitchen {

Character::Character(int x, int y) : x_(x), y_(y) {}

void Character::set_position(int x, int y) {
  x_ = x;
  y_ = y;
}

std::string Character::HeldName() const {
  const Item* item = held();
  return item == nullptr ? std::string() : item->DisplayName();
}

std::string Character::HandsName() const {
  std::string text;
  for (const auto& item : hands_) {
    if (item == nullptr) {
      continue;
    }
    if (!text.empty()) {
      text += " + ";
    }
    text += item->DisplayName();
  }
  return text;
}

bool Character::PickUp(std::unique_ptr<Item> item) {
  if (item == nullptr || !has_free_hand()) {
    return false;
  }
  hands_.push_back(std::move(item));
  return true;
}

std::unique_ptr<Item> Character::Drop() { return Drop(0); }

std::unique_ptr<Item> Character::Drop(int index) {
  if (index < 0 || index >= static_cast<int>(hands_.size())) {
    return nullptr;
  }
  const auto it = hands_.begin() + index;
  std::unique_ptr<Item> taken = std::move(*it);
  hands_.erase(it);
  return taken;
}

void Character::DropAll() { hands_.clear(); }

bool Character::Move(Direction direction, const std::function<bool(int, int)>& can_enter) {
  // 朝向只在真的走动之后才更新。原来先赋值再判通行，导致顶着工位或墙
  // 按方向键时人没动却已经回头：取完料面朝背面（看不见脸），右手一按
  // D 就被墙面把脸转正，看起来像凭空转身。
  int next_x = x_;
  int next_y = y_;
  switch (direction) {
    case Direction::kUp:
      --next_y;
      break;
    case Direction::kDown:
      ++next_y;
      break;
    case Direction::kLeft:
      --next_x;
      break;
    case Direction::kRight:
      ++next_x;
      break;
  }
  if (!can_enter(next_x, next_y)) {
    return false;
  }
  facing_ = direction;
  x_ = next_x;
  y_ = next_y;
  return true;
}

void Character::FrontPosition(int* out_x, int* out_y) const {
  *out_x = x_;
  *out_y = y_;
  switch (facing_) {
    case Direction::kUp:
      --*out_y;
      break;
    case Direction::kDown:
      ++*out_y;
      break;
    case Direction::kLeft:
      --*out_x;
      break;
    case Direction::kRight:
      ++*out_x;
      break;
  }
}

}  // namespace kitchen
