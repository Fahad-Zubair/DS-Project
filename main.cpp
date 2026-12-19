// FraudShield - Smart Banking Fraud Detection & Risk Alert System
#include "backend.hpp"
#include "gui.hpp"
#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <iostream>

int main(int argc, char* argv[]) {
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--test") {
            fs::DynArray<fs::TestResult> rs = fs::FraudEngine::runAllUnitTests();
            int pass = 0;
            std::cout << "=== FraudShield Unit & Edge-Case Test Suite ===\n";
            for (int r = 0; r < rs.size(); ++r) {
                std::cout << (rs[r].passed ? "[PASS] " : "[FAIL] ") << rs[r].name << " -> " << rs[r].message << "\n";
                if (rs[r].passed) ++pass;
            }
            std::cout << "Summary: " << pass << " / " << rs.size() << " passed.\n";
            return (pass == rs.size()) ? 0 : 1;
        }
    }

    QApplication app(argc, argv);
    app.setApplicationName("FraudShield");
    app.setStyle("Fusion");
    app.setStyleSheet(fsgui::buildAppStyleSheet());

    QString ad = QCoreApplication::applicationDirPath();
    if (!QFileInfo::exists("fraudshield_config.txt") && QFileInfo::exists(ad + "/../fraudshield_config.txt")) QDir::setCurrent(ad + "/..");
    else if (!QFileInfo::exists("fraudshield_config.txt") && QFileInfo::exists(ad + "/../../fraudshield_config.txt")) QDir::setCurrent(ad + "/../..");

    fsgui::FraudShieldWindow win;
    win.show();
    return app.exec();
}
