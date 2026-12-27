#ifndef COOKED_KITCHEN_CORE_ORDER_H_
#define COOKED_KITCHEN_CORE_ORDER_H_

#include <deque>
#include <string>
#include <vector>

#include "core/game_types.h"

namespace kitchen {

// 一张订单。记录目标菜品、剩余时间和当前状态。
class Order {
 public:
  Order(int id, std::string recipe_id, std::string dish_name, int score, float seconds);

  int id() const { return id_; }
  const std::string& recipe_id() const { return recipe_id_; }
  const std::string& dish_name() const { return dish_name_; }
  int score() const { return score_; }
  float remaining() const { return remaining_; }
  float total() const { return total_; }
  OrderState state() const { return state_; }

  // 推进倒计时。归零时状态转为已超时，返回 true 表示本次调用刚好超时。
  bool Tick(float dt);
  void MarkServed() { state_ = OrderState::kServed; }
  bool active() const { return state_ == OrderState::kActive; }

  // 剩余时间占初始时间的比例，用于界面画进度条。
  float RemainingRatio() const;

 private:
  int id_;
  std::string recipe_id_;
  std::string dish_name_;
  int score_;
  float remaining_;
  float total_;
  OrderState state_ = OrderState::kActive;
};

// 订单队列。负责按配置投放订单、推进倒计时、按菜品匹配结算。
// 同菜品多张订单时按创建顺序取最早的一张，保证行为可预期。
class OrderBoard {
 public:
  // 投放一张订单。返回订单 id。
  int Spawn(const std::string& recipe_id, const std::string& dish_name, int score,
            float seconds);

  // 推进所有进行中订单的倒计时。返回本次刚好超时的菜品名列表，
  // 供上层立刻给出可见的超时反馈。
  std::vector<std::string> Tick(float dt);

  // 交付一份菜品。命中则结算并返回 true，同时通过 score_out 给出得分。
  bool Deliver(const std::string& recipe_id, int* score_out);

  // 当前所有进行中的订单。
  std::vector<const Order*> ActiveOrders() const;

  // 当前进行中、且菜品为指定 id 的订单张数。
  int ActiveCountOf(const std::string& recipe_id) const;

  // 已放出（含已结算）的同菜品订单张数，用于估算"这种菜还会不会来"。
  int SpawnedCountOf(const std::string& recipe_id) const;

  int served_count() const { return served_count_; }
  int expired_count() const { return expired_count_; }
  int total_orders() const { return static_cast<int>(orders_.size()); }

  // 是否还有进行中的订单。关卡结束时用它判断能否提前结算。
  bool HasActive() const;

 private:
  std::deque<Order> orders_;
  int next_id_ = 1;
  int served_count_ = 0;
  int expired_count_ = 0;
};

}  // namespace kitchen

#endif  // COOKED_KITCHEN_CORE_ORDER_H_
