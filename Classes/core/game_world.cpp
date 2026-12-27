#include "core/game_world.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace kitchen {
namespace {

std::unique_ptr<Station> MakeStation(const StationSpec& spec) {
  switch (spec.type) {
    case StationType::kCrate:
      return std::unique_ptr<Station>(new CrateStation(spec.x, spec.y, spec.ingredient));
    case StationType::kCuttingBoard:
      return std::unique_ptr<Station>(new CuttingBoardStation(spec.x, spec.y));
    case StationType::kStove:
      return std::unique_ptr<Station>(new StoveStation(spec.x, spec.y));
    case StationType::kPlate:
      return std::unique_ptr<Station>(new PlateStation(spec.x, spec.y));
    case StationType::kServing:
      return std::unique_ptr<Station>(new ServingStation(spec.x, spec.y));
    case StationType::kTrash:
      return std::unique_ptr<Station>(new TrashStation(spec.x, spec.y));
  }
  return nullptr;
}

}  // namespace

GameWorld::GameWorld(const LevelData& level, const RecipeBook& recipes)
    : level_(level),
      recipes_(recipes),
      character_(level.start_x, level.start_y),
      remaining_(level.duration) {
  for (const auto& spec : level_.stations) {
    std::unique_ptr<Station> station = MakeStation(spec);
    if (station != nullptr) {
      stations_.push_back(std::move(station));
    }
  }
}

void GameWorld::Start() {
  character_.set_position(level_.start_x, level_.start_y);
  // Start 表示完整重开：手上的物品和朝向都不能从上一局带过来。
  character_.DropAll();
  character_.Turn(Direction::kDown);
  for (auto& station : stations_) {
    station->Reset();
  }
  orders_ = OrderBoard();
  score_ = 0;
  elapsed_ = 0.0f;
  remaining_ = level_.duration;
  next_order_index_ = 0;
  // 开局立刻给第一单（计时器先垫满一个间隔），不至于让玩家空等。
  order_clock_ = level_.orders_interval;
  order_gap_ = std::max(0.5f, level_.orders_interval);
  orders_spawned_ = 0;
  phase_ = LevelPhase::kPlaying;
  paused_ = false;
  message_.clear();
  ++version_;
  SpawnDueOrders();
}

void GameWorld::Update(float dt) {
  if (phase_ == LevelPhase::kFinished || paused_) {
    return;
  }

  elapsed_ += dt;
  remaining_ -= dt;
  if (remaining_ < 0.0f) {
    remaining_ = 0.0f;
  }

  for (auto& station : stations_) {
    station->Update(dt, *this);
  }
  // 超时订单立即给出可见提示：底部消息条显示「订单超时：<菜名>」。
  const std::vector<std::string> expired = orders_.Tick(dt);
  if (!expired.empty()) {
    std::string text = "订单超时：";
    for (size_t i = 0; i < expired.size(); ++i) {
      if (i > 0) {
        text += "、";
      }
      text += expired[i];
    }
    ShowMessage(text);
  }
  if (level_.orders_continuous) {
    order_clock_ += dt;
    SpawnFromPool();
  } else {
    SpawnDueOrders();
  }
  CheckFinish();
  ++version_;
}

const Recipe* GameWorld::PickRecipe() const {
  std::vector<const Recipe*> candidates;
  if (!level_.order_pool.empty()) {
    for (const auto& id : level_.order_pool) {
      const Recipe* recipe = recipes_.FindById(id);
      if (recipe != nullptr) {
        candidates.push_back(recipe);
      }
    }
  } else {
    for (const auto& recipe : recipes_.all()) {
      candidates.push_back(&recipe);
    }
  }
  if (candidates.empty()) {
    return nullptr;
  }

  // 先排除场上已经在做的菜。玩家一次只能端一盘，同菜叠单会白等。
  std::vector<const Recipe*> fresh;
  for (const Recipe* recipe : candidates) {
    if (orders_.ActiveCountOf(recipe->id()) == 0) {
      fresh.push_back(recipe);
    }
  }
  const std::vector<const Recipe*>& pool = fresh.empty() ? candidates : fresh;

  // 再排除已经放过太多次的，保证一局里菜品分布均匀。
  int min_spawned = -1;
  for (const Recipe* recipe : pool) {
    const int n = orders_.SpawnedCountOf(recipe->id());
    if (min_spawned < 0 || n < min_spawned) {
      min_spawned = n;
    }
  }
  std::vector<const Recipe*> fair;
  for (const Recipe* recipe : pool) {
    if (orders_.SpawnedCountOf(recipe->id()) == min_spawned) {
      fair.push_back(recipe);
    }
  }

  const int pick = static_cast<int>(std::rand() % fair.size());
  return fair[static_cast<size_t>(pick)];
}

bool GameWorld::SpawnFromPool() {
  bool spawned = false;
  // 开局立刻给第一单，之后按间隔补。离结束太近就不再放了，
  // 否则玩家接到一张注定做不完的单，只会计入超时。
  while (order_clock_ >= order_gap_ && remaining_ > 6.0f) {
    order_clock_ -= order_gap_;
    // 并发到顶就不再放，等有单结算后继续。
    if (static_cast<int>(orders_.ActiveOrders().size()) >= level_.orders_concurrency) {
      break;
    }
    const Recipe* recipe = PickRecipe();
    if (recipe == nullptr) {
      break;
    }
    orders_.Spawn(recipe->id(), recipe->display_name(), recipe->score(),
                  recipe->order_seconds());
    ++orders_spawned_;
    spawned = true;
    // 投放间隔在配置值上下浮动，避免节奏完全可预测。
    const float jitter = 0.80f + 0.40f * static_cast<float>(std::rand() % 1000) / 1000.0f;
    // 夹一个下限：orders_interval 被配成 0 时，order_clock_ -= 0 会让这个
    // while 永远转不完，游戏直接卡死在补单逻辑里。
    order_gap_ = std::max(0.5f, level_.orders_interval * jitter);
  }
  return spawned;
}

void GameWorld::SpawnDueOrders() {
  while (next_order_index_ < static_cast<int>(level_.orders.size())) {
    const OrderSpec& spec = level_.orders[next_order_index_];
    if (spec.delay > elapsed_) {
      break;
    }
    const Recipe* recipe = recipes_.FindById(spec.recipe_id);
    if (recipe != nullptr) {
      orders_.Spawn(recipe->id(), recipe->display_name(), recipe->score(),
                    recipe->order_seconds());
    }
    ++next_order_index_;
  }
}

void GameWorld::CheckFinish() {
  if (remaining_ > 0.0f) {
    return;
  }
  // 时间耗尽后，场上仍有进行中订单时继续计分，全部结算完才结束。
  if (orders_.HasActive()) {
    return;
  }
  phase_ = LevelPhase::kFinished;
}

void GameWorld::MoveCharacter(Direction direction) {
  if (phase_ == LevelPhase::kFinished || paused_) {
    return;
  }
  character_.Move(direction, [this](int x, int y) { return CanEnter(x, y); });
  ++version_;
}

const Station* GameWorld::InteractionTarget(Direction* target_direction) const {
  if (phase_ == LevelPhase::kFinished) {
    return nullptr;
  }
  // 与 Interact 共用：正前方优先，随后是其余相邻格。
  const int dx[4] = {0, 0, -1, 1};
  const int dy[4] = {-1, 1, 0, 0};
  const Direction dirs[4] = {Direction::kUp, Direction::kDown, Direction::kLeft,
                             Direction::kRight};
  int order[4] = {0, 1, 2, 3};
  int front_slot = 0;
  for (int i = 0; i < 4; ++i) {
    if (dirs[i] == character_.facing()) {
      front_slot = i;
      break;
    }
  }
  order[0] = front_slot;
  int n = 1;
  for (int i = 0; i < 4; ++i) {
    if (i != front_slot) {
      order[n++] = i;
    }
  }
  for (int k = 0; k < 4; ++k) {
    const int i = order[k];
    const Station* candidate = StationAt(character_.x() + dx[i], character_.y() + dy[i]);
    if (candidate != nullptr) {
      if (target_direction != nullptr) {
        *target_direction = dirs[i];
      }
      return candidate;
    }
  }
  return nullptr;
}

void GameWorld::Interact() {
  if (phase_ == LevelPhase::kFinished || paused_) {
    return;
  }
  Direction target_direction = character_.facing();
  const Station* target = InteractionTarget(&target_direction);
  if (target == nullptr) {
    ShowMessage("附近没有可交互的工位");
    return;
  }
  Station* station = MutableStationAt(target->x(), target->y());
  if (station == nullptr) {
    return;
  }

  // 高亮、底部提示和真实交互都指向同一个工位；操作上方台面时自动背对。
  character_.Turn(target_direction);
  station->Interact(character_, *this);
  ++version_;
}

bool GameWorld::DeliverDish(const Dish& dish, int* score_out) {
  int gained = 0;
  if (!orders_.Deliver(dish.recipe_id(), &gained)) {
    return false;
  }
  score_ += gained;
  if (score_out != nullptr) {
    *score_out = gained;
  }
  return true;
}

void GameWorld::ShowMessage(const std::string& message) {
  message_ = message;
  ++message_seq_;
  ++version_;
}

bool GameWorld::CanEnter(int x, int y) const {
  if (level_.IsWall(x, y)) {
    return false;
  }
  return StationAt(x, y) == nullptr;
}

bool GameWorld::ReorderStationRow(int y, int from_index, int to_index) {
  std::vector<Station*> row;
  for (auto& station : stations_) {
    if (station->y() == y) {
      row.push_back(station.get());
    }
  }
  std::sort(row.begin(), row.end(),
            [](const Station* a, const Station* b) { return a->x() < b->x(); });
  const int count = static_cast<int>(row.size());
  if (from_index < 0 || from_index >= count) {
    return false;
  }
  to_index = std::max(0, std::min(count - 1, to_index));
  if (from_index == to_index) {
    return false;
  }
  // 只交换原有槽位里的工位，保留每个槽位原本的 x。
  // 稀疏排（例如第二关 x=1 与 x=10）不能重排后挤到左边变成连续一排。
  std::vector<int> slots;
  slots.reserve(row.size());
  for (const Station* station : row) {
    slots.push_back(station->x());
  }
  Station* moving = row[from_index];
  row.erase(row.begin() + from_index);
  row.insert(row.begin() + to_index, moving);
  for (int i = 0; i < count; ++i) {
    row[i]->SetPosition(slots[static_cast<size_t>(i)], y);
  }
  ++version_;
  return true;
}

const Station* GameWorld::StationAt(int x, int y) const {
  for (const auto& station : stations_) {
    if (station->x() == x && station->y() == y) {
      return station.get();
    }
  }
  return nullptr;
}

Station* GameWorld::MutableStationAt(int x, int y) {
  for (auto& station : stations_) {
    if (station->x() == x && station->y() == y) {
      return station.get();
    }
  }
  return nullptr;
}

}  // namespace kitchen
