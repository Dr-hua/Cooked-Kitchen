#include "core/order.h"

#include <algorithm>

namespace kitchen {

Order::Order(int id, std::string recipe_id, std::string dish_name, int score, float seconds)
    : id_(id),
      recipe_id_(std::move(recipe_id)),
      dish_name_(std::move(dish_name)),
      score_(score),
      remaining_(seconds),
      total_(seconds) {}

bool Order::Tick(float dt) {
  if (state_ != OrderState::kActive) {
    return false;
  }
  remaining_ -= dt;
  if (remaining_ > 0.0f) {
    return false;
  }
  remaining_ = 0.0f;
  state_ = OrderState::kExpired;
  return true;
}

float Order::RemainingRatio() const {
  if (total_ <= 0.0f) {
    return 0.0f;
  }
  return remaining_ / total_;
}

int OrderBoard::Spawn(const std::string& recipe_id, const std::string& dish_name, int score,
                      float seconds) {
  const int id = next_id_++;
  orders_.push_back(Order(id, recipe_id, dish_name, score, seconds));
  return id;
}

std::vector<std::string> OrderBoard::Tick(float dt) {
  std::vector<std::string> expired;
  for (auto& order : orders_) {
    if (order.Tick(dt)) {
      ++expired_count_;
      expired.push_back(order.dish_name());
    }
  }
  return expired;
}

bool OrderBoard::Deliver(const std::string& recipe_id, int* score_out) {
  // 按创建顺序找第一张同菜品的进行中订单。
  auto found = std::find_if(orders_.begin(), orders_.end(), [&recipe_id](const Order& order) {
    return order.active() && order.recipe_id() == recipe_id;
  });
  if (found == orders_.end()) {
    return false;
  }
  found->MarkServed();
  ++served_count_;
  if (score_out != nullptr) {
    *score_out = found->score();
  }
  return true;
}

std::vector<const Order*> OrderBoard::ActiveOrders() const {
  std::vector<const Order*> active;
  for (const auto& order : orders_) {
    if (order.active()) {
      active.push_back(&order);
    }
  }
  return active;
}

int OrderBoard::ActiveCountOf(const std::string& recipe_id) const {
  int n = 0;
  for (const auto& order : orders_) {
    if (order.active() && order.recipe_id() == recipe_id) {
      ++n;
    }
  }
  return n;
}

int OrderBoard::SpawnedCountOf(const std::string& recipe_id) const {
  int n = 0;
  for (const auto& order : orders_) {
    if (order.recipe_id() == recipe_id) {
      ++n;
    }
  }
  return n;
}

bool OrderBoard::HasActive() const {
  return std::any_of(orders_.begin(), orders_.end(),
                     [](const Order& order) { return order.active(); });
}

}  // namespace kitchen
