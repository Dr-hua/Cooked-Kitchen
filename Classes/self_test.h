#ifndef COOKED_KITCHEN_SELF_TEST_H_
#define COOKED_KITCHEN_SELF_TEST_H_

namespace cooked_kitchen {

// 配置自检。把 kitchen.json 加载进来逐关校验：地形尺寸、工位边界与重叠、
// 订单池里每道菜谱的原料是否都有取料口、切配与加热工位是否齐备。
// 返回 0 表示全部通过，非 0 是有失败项。由环境变量 CK_SELFTEST 触发。
int RunSelfTest();

}  // namespace cooked_kitchen

#endif  // COOKED_KITCHEN_SELF_TEST_H_
