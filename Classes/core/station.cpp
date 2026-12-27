#include "core/station.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "core/character.h"

namespace kitchen {

Station::Station(StationType type, int x, int y) : type_(type), x_(x), y_(y) {}

void Station::Reset() { slot_.reset(); }

bool Station::TakeFromCharacter(Character& character) {
  if (slot_ != nullptr) {
    return false;
  }
  // 取走角色手中本工位接受的那件（单持下至多一件）。
  // 不接受就返回 false，调用方据此给「这份食材不能再切了」之类的提示。
  for (int hand = 0; hand < character.held_count(); ++hand) {
    const Item* item = character.held(hand);
    if (item != nullptr && Accepts(*item)) {
      slot_ = character.Drop(hand);
      return true;
    }
  }
  return false;
}

bool Station::GiveToCharacter(Character& character) {
  if (slot_ == nullptr || !character.has_free_hand()) {
    return false;
  }
  return character.PickUp(std::move(slot_));
}

bool Station::CharacterHasAccepted(const Character& character) const {
  for (int hand = 0; hand < character.held_count(); ++hand) {
    const Item* item = character.held(hand);
    if (item != nullptr && Accepts(*item)) {
      return true;
    }
  }
  return false;
}

// ---------------------------------------------------------------- 取料口

CrateStation::CrateStation(int x, int y, IngredientType ingredient)
    : Station(StationType::kCrate, x, y), ingredient_(ingredient) {}

bool CrateStation::Interact(Character& character, StationHost& host) {
  // 手上已有物品就拿不了，必须先放下或交出。
  if (!character.has_free_hand()) {
    host.ShowMessage("手上已经拿着东西，先放下再取料");
    return false;
  }
  return character.PickUp(std::unique_ptr<Item>(new Ingredient(ingredient_, ProcessState::kRaw)));
}

std::string CrateStation::StatusText() const {
  return std::string(ToString(ingredient_));
}

// ---------------------------------------------------------------- 切配台

CuttingBoardStation::CuttingBoardStation(int x, int y)
    : Station(StationType::kCuttingBoard, x, y) {}

bool CuttingBoardStation::CanStartChopping() const {
  if (slot_ == nullptr) {
    return false;
  }
  const Ingredient* ingredient = dynamic_cast<const Ingredient*>(slot_.get());
  return ingredient != nullptr && ingredient->CanBeChopped();
}

bool CuttingBoardStation::Accepts(const Item& item) const {
  const Ingredient* ingredient = dynamic_cast<const Ingredient*>(&item);
  return ingredient != nullptr && ingredient->CanBeChopped();
}

bool CuttingBoardStation::Interact(Character& character, StationHost& host) {
  if (chopping_) {
    host.ShowMessage("正在切配，请稍候");
    return false;
  }
  if (slot_ == nullptr) {
    if (!TakeFromCharacter(character)) {
      // 手上没有能切的食材：空手、或者拿的全是成品菜/已切好的。
      host.ShowMessage(character.empty_handed() ? "切配台是空的，需要先放食材"
                                                : "手上没有能切的食材");
      return false;
    }
    if (!CanStartChopping()) {
      // 放上来的食材不能切，原样退回。
      GiveToCharacter(character);
      host.ShowMessage("这份食材不能再切了");
      return false;
    }
    chopping_ = true;
    progress_ = 0.0f;
    host.ShowMessage("开始切配");
    return true;
  }
  if (!GiveToCharacter(character)) {
    host.ShowMessage("手上已经拿着东西，先放下再取");
    return false;
  }
  chopping_ = false;
  progress_ = 0.0f;
  return true;
}

void CuttingBoardStation::Update(float dt, StationHost& host) {
  if (!chopping_) {
    return;
  }
  progress_ += dt;
  if (progress_ < kChopSeconds) {
    return;
  }
  chopping_ = false;
  progress_ = 0.0f;
  Ingredient* ingredient = dynamic_cast<Ingredient*>(slot_.get());
  if (ingredient != nullptr) {
    ingredient->set_state(ProcessState::kChopped);
  }
  host.ShowMessage("切配完成");
}

std::string CuttingBoardStation::StatusText() const {
  if (chopping_) {
    const int percent = static_cast<int>(progress_ / kChopSeconds * 100.0f);
    return "切配中 " + std::to_string(percent) + "%";
  }
  return slot_ == nullptr ? std::string() : slot_->DisplayName();
}

void CuttingBoardStation::Reset() {
  Station::Reset();
  chopping_ = false;
  progress_ = 0.0f;
}

// ---------------------------------------------------------------- 灶台

StoveStation::StoveStation(int x, int y) : Station(StationType::kStove, x, y) {}

bool StoveStation::CanStartCooking() const {
  if (slot_ == nullptr) {
    return false;
  }
  const Ingredient* ingredient = dynamic_cast<const Ingredient*>(slot_.get());
  return ingredient != nullptr && ingredient->CanBeCooked();
}

bool StoveStation::Accepts(const Item& item) const {
  const Ingredient* ingredient = dynamic_cast<const Ingredient*>(&item);
  return ingredient != nullptr && ingredient->CanBeCooked();
}

bool StoveStation::Interact(Character& character, StationHost& host) {
  if (slot_ == nullptr) {
    if (!TakeFromCharacter(character)) {
      host.ShowMessage(character.empty_handed() ? "灶台是空的，需要先放食材"
                                                : "手上没有能加热的食材");
      return false;
    }
    if (!CanStartCooking()) {
      GiveToCharacter(character);
      host.ShowMessage("这份食材不能再加热了");
      return false;
    }
    cooking_ = true;
    burning_ = false;
    progress_ = 0.0f;
    host.ShowMessage("开始加热");
    return true;
  }
  if (!GiveToCharacter(character)) {
    host.ShowMessage("手上已经拿着东西，先放下再取");
    return false;
  }
  cooking_ = false;
  burning_ = false;
  progress_ = 0.0f;
  return true;
}

void StoveStation::Update(float dt, StationHost& host) {
  if (!cooking_) {
    return;
  }
  progress_ += dt;
  Ingredient* ingredient = dynamic_cast<Ingredient*>(slot_.get());
  if (ingredient == nullptr) {
    return;
  }
  if (!burning_ && progress_ >= kCookSeconds) {
    ingredient->set_state(ProcessState::kCooked);
    host.ShowMessage("加热完成");
  }
  if (!burning_ && progress_ >= kCookSeconds + kBurnSeconds) {
    ingredient->set_state(ProcessState::kBurnt);
    burning_ = true;
    host.ShowMessage("食材烧焦了");
  }
}

StoveProgress StoveStation::Progress() const {
  StoveProgress info;
  // 从生到熟是第一段，从熟到糊是第二段，两段各自归一化到 0 到 1。
  const float to_cooked = progress_ / kCookSeconds;
  if (to_cooked < 1.0f) {
    info.ratio = to_cooked * 0.5f;
    return info;
  }
  const float to_burnt = (progress_ - kCookSeconds) / kBurnSeconds;
  info.after_cooked = true;
  info.ratio = 0.5f + std::min(1.0f, to_burnt) * 0.5f;
  // 烧焦区间的后半段才开始急迫提示，留出反应时间。
  if (to_burnt > 0.5f) {
    info.warn = std::min(1.0f, (to_burnt - 0.5f) * 2.0f);
  }
  return info;
}

std::string StoveStation::StatusText() const {
  if (slot_ == nullptr) {
    return std::string();
  }
  // 状态文字以食材自身的加工状态为准：烧焦和已熟都要能一眼看出来，
  // 否则加热完成后进度会一直显示 123% 这类超过 100 的数字，玩家不知道能不能取。
  const Ingredient* ingredient = dynamic_cast<const Ingredient*>(slot_.get());
  if (ingredient != nullptr) {
    if (ingredient->state() == ProcessState::kBurnt) {
      // 食材名本身已经带"烧焦"（如"烧焦肉"），不再重复前缀，
      // 免得状态文字被撑到比工位还宽、压到右边相邻的工位上。
      return slot_->DisplayName();
    }
    if (ingredient->state() == ProcessState::kCooked) {
      // 熟了但还在加热：把离烧焦还剩多久直接说出来。
      if (cooking_) {
        const float left = kBurnSeconds - (progress_ - kCookSeconds);
        if (left > 0.0f) {
          return "已熟 " + std::to_string(static_cast<int>(std::ceil(left))) + "s 后烧焦";
        }
      }
      return "已熟 " + slot_->DisplayName();
    }
  }
  if (!cooking_) {
    return slot_->DisplayName();
  }
  const int percent = static_cast<int>(progress_ / kCookSeconds * 100.0f);
  return "加热中 " + std::to_string(percent) + "%";
}

void StoveStation::Reset() {
  Station::Reset();
  cooking_ = false;
  burning_ = false;
  progress_ = 0.0f;
}

// ---------------------------------------------------------------- 装盘台

PlateStation::PlateStation(int x, int y) : Station(StationType::kPlate, x, y) {}

bool PlateStation::Interact(Character& character, StationHost& host) {
  if (!contents_.empty()) {
    const Ingredient* first = dynamic_cast<const Ingredient*>(contents_.front().get());
    if (first == nullptr) {
      // 盘上已经是成品，直接取走。
      if (!character.has_free_hand()) {
        host.ShowMessage("手上已经拿着东西，先放下再取");
        return false;
      }
      character.PickUp(std::move(contents_.front()));
      contents_.clear();
      return true;
    }
  }

  if (!character.empty_handed()) {
    // 手上拿着的东西里挑一件能上盘的。成品菜不能放回装盘台，
    // 但另一只手如果拿着原料，仍应该能放进去。
    int source_hand = -1;
    for (int hand = 0; hand < character.held_count(); ++hand) {
      const Item* item = character.held(hand);
      if (item != nullptr && item->IsIngredient()) {
        source_hand = hand;
        break;
      }
    }
    if (source_hand < 0) {
      host.ShowMessage("成品菜不能放回装盘台");
      return false;
    }
    if (contents_.size() >= 4) {
      host.ShowMessage("盘上放不下了，先取走一些");
      return false;
    }
    const Ingredient* ingredient =
        dynamic_cast<const Ingredient*>(character.held(source_hand));
    contents_.push_back(character.Drop(source_hand));
    const Recipe* recipe = host.recipes().Match(PlateSnapshot());
    if (recipe != nullptr) {
      std::vector<std::unique_ptr<Item>> used = std::move(contents_);
      contents_.clear();
      contents_.push_back(std::unique_ptr<Item>(
          new Dish(recipe->id(), recipe->display_name(), std::move(used))));
      host.ShowMessage("装盘完成：" + recipe->display_name());
      return true;
    }
    host.ShowMessage("已放入 " + ingredient->DisplayName());
    return true;
  }

  // 两手都空：从盘上取。成品整盘拿走，原料一次取一个，
  // 这样玩家堆错配料时还能一样一样拿回来，不会把整盘卡死。
  if (contents_.empty()) {
    host.ShowMessage("装盘台是空的");
    return false;
  }
  std::unique_ptr<Item> taken = std::move(contents_.front());
  contents_.erase(contents_.begin());
  if (!character.PickUp(std::move(taken))) {
    host.ShowMessage("取不下来");
    return false;
  }
  return true;
}

std::string PlateStation::StatusText() const {
  if (contents_.empty()) {
    return std::string();
  }
  if (contents_.size() == 1 && !contents_.front()->IsIngredient()) {
    return contents_.front()->DisplayName();
  }
  std::string text;
  for (const auto& item : contents_) {
    if (!text.empty()) {
      text += " + ";
    }
    text += item->DisplayName();
  }
  return text;
}

std::vector<std::pair<IngredientType, ProcessState>> PlateStation::PlateSnapshot() const {
  std::vector<std::pair<IngredientType, ProcessState>> snapshot;
  snapshot.reserve(contents_.size());
  for (const auto& item : contents_) {
    const Ingredient* ingredient = dynamic_cast<const Ingredient*>(item.get());
    if (ingredient != nullptr) {
      snapshot.push_back(std::make_pair(ingredient->type(), ingredient->state()));
    }
  }
  return snapshot;
}

void PlateStation::Reset() {
  contents_.clear();
  slot_.reset();
}

// ---------------------------------------------------------------- 出餐口

ServingStation::ServingStation(int x, int y) : Station(StationType::kServing, x, y) {}

bool ServingStation::Interact(Character& character, StationHost& host) {
  // 看手上是不是成品菜。
  int dish_hand = -1;
  for (int hand = 0; hand < character.held_count(); ++hand) {
    if (dynamic_cast<const Dish*>(character.held(hand)) != nullptr) {
      dish_hand = hand;
      break;
    }
  }
  if (dish_hand < 0) {
    host.ShowMessage(character.empty_handed() ? "手上没有可交付的菜品"
                                              : "只能交付装好的成品菜");
    return false;
  }
  const Dish* dish = dynamic_cast<const Dish*>(character.held(dish_hand));
  int gained = 0;
  const bool matched = host.DeliverDish(*dish, &gained);
  if (!matched) {
    host.ShowMessage("没有对应订单，菜品退回");
    return false;
  }
  character.Drop(dish_hand);
  host.ShowMessage("出餐成功 +" + std::to_string(gained));
  return true;
}

std::string ServingStation::StatusText() const { return "出餐"; }

// ---------------------------------------------------------------- 垃圾桶

TrashStation::TrashStation(int x, int y) : Station(StationType::kTrash, x, y) {}

bool TrashStation::Interact(Character& character, StationHost& host) {
  if (character.empty_handed()) {
    host.ShowMessage("手上没有可丢弃的物品");
    return false;
  }
  const std::string name = character.HeldName();
  character.Drop();
  host.ShowMessage("已丢弃 " + name);
  return true;
}

std::string TrashStation::StatusText() const { return "丢弃"; }

}  // namespace kitchen
