/****************************************************************************
 Copyright (c) 2017-2018 Xiamen Yaji Software Co., Ltd.
 
 http://www.cocos2d-x.org
 
 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:
 
 The above copyright notice and this permission notice shall be included in
 all copies or substantial portions of the Software.
 
 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 THE SOFTWARE.
 ****************************************************************************/

#include "AppDelegate.h"
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
#include <windows.h>
#include <imm.h>
#pragma comment(lib, "imm32.lib")
#endif
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <string>

#include "GameScene.h"
#include "focus_gate.h"
#include "config_store.h"
#include "MenuScene.h"
#include "LevelSelectScene.h"
#include "ResultScene.h"
#include "self_test.h"

// #define USE_AUDIO_ENGINE 1
// #define USE_SIMPLE_AUDIO_ENGINE 1

#if USE_AUDIO_ENGINE && USE_SIMPLE_AUDIO_ENGINE
#error "Don't use AudioEngine and SimpleAudioEngine at the same time. Please just select one in your game!"
#endif

#if USE_AUDIO_ENGINE
#include "audio/include/AudioEngine.h"
using namespace cocos2d::experimental;
#elif USE_SIMPLE_AUDIO_ENGINE
#include "audio/include/SimpleAudioEngine.h"
using namespace CocosDenshion;
#endif

USING_NS_CC;

static cocos2d::Size designResolutionSize = cocos2d::Size(1920, 1080);
static cocos2d::Size smallResolutionSize = cocos2d::Size(1920, 1080);
static cocos2d::Size mediumResolutionSize = cocos2d::Size(1920, 1080);
static cocos2d::Size largeResolutionSize = cocos2d::Size(1920, 1080);

#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
// 设计分辨率固定 1920x1080，窗口开到桌面能容纳的最大 16:9。
// 布局坐标不变，窗口变大等于提高采样密度：边缘更干净，同样字号的
// 字在屏幕上物理像素更多，看着就更大更清楚。
static cocos2d::Size MaxWindowSize() {
  RECT work;
  if (!SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0)) {
    return cocos2d::Size(designResolutionSize.width, designResolutionSize.height);
  }
  // 留出标题栏与边框：横向 48，纵向 96。
  const float avail_w = static_cast<float>(work.right - work.left) - 48.0f;
  const float avail_h = static_cast<float>(work.bottom - work.top) - 96.0f;
  float w = avail_w;
  float h = w * 9.0f / 16.0f;
  if (h > avail_h) {
    h = avail_h;
    w = h * 16.0f / 9.0f;
  }
  // 上限只防超高 DPI 屏把窗口撑爆，本机 2560x1600 正好用满宽度。
  if (w > 2560.0f) {
    w = 2560.0f;
    h = w * 9.0f / 16.0f;
  }
  return cocos2d::Size(std::floor(w), std::floor(h));
}
#endif

AppDelegate::AppDelegate()
{
}

AppDelegate::~AppDelegate() 
{
#if USE_AUDIO_ENGINE
    AudioEngine::end();
#elif USE_SIMPLE_AUDIO_ENGINE
    SimpleAudioEngine::end();
#endif
}

// if you want a different context, modify the value of glContextAttrs
// it will affect all platforms
void AppDelegate::initGLContextAttrs()
{
    // set OpenGL context attributes: red,green,blue,alpha,depth,stencil,multisamplesCount
    GLContextAttrs glContextAttrs = {8, 8, 8, 8, 24, 8, 4};

    GLView::setGLContextAttrs(glContextAttrs);
}

// if you want to use the package manager to install more packages,  
// don't modify or remove this function
static int register_all_packages()
{
    return 0; //flag for packages manager
}

bool AppDelegate::applicationDidFinishLaunching() {
    // 配置自检：CK_SELFTEST=1 时只跑校验并退出，用来验证关卡数据没有缺料。
    if (getenv("CK_SELFTEST") != nullptr) {
        const int rc = cooked_kitchen::RunSelfTest();
        std::fflush(stdout);
        exit(rc);
    }
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
  // 系统缩放 150% 时，cocos 以为窗口有 1280x720，实际只有 853x480 的像素可画，
  // 于是整张地图被裁掉右侧和下侧。声明 DPI 感知后拿到的才是真实像素。
  SetProcessDPIAware();
#endif
    // initialize director
    auto director = Director::getInstance();
    auto glview = director->getOpenGLView();
    if(!glview) {
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32) || (CC_TARGET_PLATFORM == CC_PLATFORM_MAC) || (CC_TARGET_PLATFORM == CC_PLATFORM_LINUX)
        const cocos2d::Size win = MaxWindowSize();
        glview = GLViewImpl::createWithRect("CookedKitchen", cocos2d::Rect(0, 0, win.width, win.height), 1.0f, true);
#else
        glview = GLViewImpl::create("HelloCpp");
#endif
        director->setOpenGLView(glview);
    }

#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
    // GLFW 创建的窗口默认会关联系统输入法。中文输入法下按 W/A/S/D 会弹出
    // 候选框，看起来像在打字，而移动靠 GetAsyncKeyState 轮询照样生效。
    // 这里把 IME 上下文从窗口上摘掉，键盘输入只走游戏自身。
    if (auto* desktop_view = dynamic_cast<GLViewImpl*>(glview)) {
        HWND game_hwnd = desktop_view->getWin32Window();
        if (game_hwnd != nullptr) {
            ImmAssociateContext(game_hwnd, nullptr);
        }
    }
#endif


    // turn off display FPS
    director->setDisplayStats(false);

    // set FPS. the default value is 1.0/60 if you don't call this
    director->setAnimationInterval(1.0f / 60);

    // Set the design resolution
    glview->setDesignResolutionSize(designResolutionSize.width, designResolutionSize.height, ResolutionPolicy::SHOW_ALL);
    // 布局按 1920x1080 设计坐标算，窗口开大之后由 SHOW_ALL 负责放大。
    // 但 Label 的纹理是按 fontSize * contentScaleFactor 生成的：这个值留 1.0，
    // 字号 20 的字只有 20px 纹理，被拉到 1.5 倍显示就是一片模糊。
    // 所以按实际窗口比例给倍率，让字纹理和屏幕像素一一对应。
    // 下限取 2.0：这个值只在启动时算一次，用户之后把窗口拖大（本机最大化到
    // 2560x1600，倍率 2.0）不会重新计算，按启动尺寸给 1.5 就会被拉伸成糊字。
    // 固定不低于 2.0，小窗口时字纹理过剩但缩小显示无损，大窗口时正好 1:1。
    // 关键：纹理密度必须比屏幕缩放比高出一截，否则就是 1:1 硬碰硬，
    // 加一点点双线性过滤就糊。实测同一份代码在 1920 宽窗口下锐度 71.9，
    // 拉到 2512 宽只剩 67.2 —— 因为倍率一直是 2.0，窗口一大，
    // 纹理像素和屏幕像素正好相等，一点余量都不剩。
    // 这里改成「窗口倍率 × 1.5，且不低于 3.0」，让字始终是超采样的；
    // 上限 4.0 防止 4K 屏把每张字纹理做成天文数字。
    const float win_scale = glview->getFrameSize().width / designResolutionSize.width;
    director->setContentScaleFactor(std::min(4.0f, std::max(3.0f, win_scale * 1.5f)));

    register_all_packages();

    // 调试直入：设置环境变量 CK_LEVEL=0/1/... 可跳过菜单直接进指定关卡，
    // 方便自动化截图验证；不设则正常从主菜单开始。
    Scene* scene = nullptr;
    // CK_RESULT=win|fail 直接进结算页，用于检查该页排版。
    if (const char* rs = getenv("CK_RESULT")) {
        const bool win = (std::string(rs) == "win");
        std::string result_level = "第一关 · 街角小店";
        int result_target = 300;
        // 调试结算页时也允许用 CK_LEVEL=1 核对第二关标题，避免把标题写死。
        if (const char* lv = getenv("CK_LEVEL")) {
            std::string cfg_err;
            if (ConfigStore::Get().Load(&cfg_err)) {
                const int index = atoi(lv);
                const auto& levels = ConfigStore::Get().config().levels.levels;
                if (index >= 0 && index < static_cast<int>(levels.size())) {
                    result_level = levels[static_cast<size_t>(index)].name;
                    result_target = levels[static_cast<size_t>(index)].target_score;
                    GameScene::set_pending_level(index);
                }
            }
        }
        ResultScene::SetResult(win, win ? result_target + 20 : 0, result_target, win ? 11 : 0,
                               win ? 0 : 11, 11, result_level);
        scene = ResultScene::createScene();
    } else if (const char* sc = getenv("CK_SCENE")) {
      // 调试直入选关页，方便截图验证这一页的排版。
      if (std::string(sc) == "select") {
        scene = LevelSelectScene::createScene();
      } else {
        scene = MenuScene::createScene();
      }
    } else if (const char* lv = getenv("CK_LEVEL")) {
        std::string cfg_err;
        ConfigStore::Get().Load(&cfg_err);
        GameScene::set_pending_level(atoi(lv));
        scene = GameScene::createScene();
    } else {
        scene = MenuScene::createScene();
    }

    // F11 切换全屏。本机 GLFW 的键码映射不可用（事件能到但 code 恒为
    // KEY_NONE），主场景因此改用 GetAsyncKeyState 轮询，这里也走同一条路：
    // 每帧读一次物理键状态，只在前台是本进程时才响应。
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
    Director::getInstance()->getScheduler()->schedule(
        [](float) {
            static bool prev_down = false;
            const bool focused = cooked_kitchen::focus_gate::KeyboardIsOurs();
            const bool down = focused && ((GetAsyncKeyState(VK_F11) & 0x8000) != 0);
            const bool fired = down && !prev_down;
            prev_down = down;
            if (!fired) {
                return;
            }
            auto* view = dynamic_cast<cocos2d::GLViewImpl*>(
                cocos2d::Director::getInstance()->getOpenGLView());
            if (view == nullptr) {
                return;
            }
            if (view->isFullscreen()) {
                const cocos2d::Size win = MaxWindowSize();
                view->setWindowed(static_cast<int>(win.width), static_cast<int>(win.height));
            } else {
                view->setFullscreen();
            }
        },
        nullptr, 0.0f, false, "ck_f11_poll");
#endif

    // run
    director->runWithScene(scene);

    return true;
}

// This function will be called when the app is inactive. Note, when receiving a phone call it is invoked.
void AppDelegate::applicationDidEnterBackground() {
    Director::getInstance()->stopAnimation();

#if USE_AUDIO_ENGINE
    AudioEngine::pauseAll();
#elif USE_SIMPLE_AUDIO_ENGINE
    SimpleAudioEngine::getInstance()->pauseBackgroundMusic();
    SimpleAudioEngine::getInstance()->pauseAllEffects();
#endif
}

// this function will be called when the app is active again
void AppDelegate::applicationWillEnterForeground() {
    Director::getInstance()->startAnimation();

#if USE_AUDIO_ENGINE
    AudioEngine::resumeAll();
#elif USE_SIMPLE_AUDIO_ENGINE
    SimpleAudioEngine::getInstance()->resumeBackgroundMusic();
    SimpleAudioEngine::getInstance()->resumeAllEffects();
#endif
}
