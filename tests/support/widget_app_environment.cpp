#include <gtest/gtest.h>
#include <QApplication>

// 控件需要 QApplication；其它测试文件按需创建的是 QCoreApplication，
// 用全局环境在所有测试之前建好，它们看到 qApp 已存在就会直接复用。
// 放在公共文件里，新增的界面测试不必隐式依赖某个具体测试文件。
namespace {
class WidgetAppEnvironment : public ::testing::Environment {
public:
    void SetUp() override {
        if (!qApp) {
            // 默认离屏平台：控件 show() 不会在真桌面弹窗、QCursor::setPos 不会动真鼠标，
            // 也不依赖显示器（CI）。要在真桌面上验证焦点/置顶等行为，设 IMEAUDIO_TEST_NATIVE=1
            if (qEnvironmentVariableIntValue("IMEAUDIO_TEST_NATIVE") == 0
                && qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) {
                qputenv("QT_QPA_PLATFORM", "offscreen");
            }
            static int argc = 0;
            static char* argv[] = { nullptr };
            new QApplication(argc, argv);
        }
    }
};
const auto* const kWidgetApp = ::testing::AddGlobalTestEnvironment(new WidgetAppEnvironment);
} // namespace
