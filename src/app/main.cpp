#include "MainWin.h"
#include "Application.h"
#include "utils/AppPaths.h"
#include "utils/SingleInstanceGuard.h"
#include "ui/controls/PermissionGuideDialog.h"

#include <cstdio>
#include <iostream>
#include <vector>
#include <fstream>
#include "cxx-api.h"

void test() {
    const std::string modelDir = "B:/Project/SW/SW_Ime_Audio/app/RelWithDebInfo/sherpa/models/sherpa-onnx-streaming-zipformer-ctc-zh-int8-2025-06-30";
    const std::string tokensPath = modelDir + "/tokens.txt";
    const std::string modelPath = modelDir + "/model.int8.onnx"; 

    {
        std::ifstream tokensFile(tokensPath, std::ios::binary | std::ios::ate);
        std::ifstream modelFile(modelPath, std::ios::binary | std::ios::ate);

        if (!tokensFile.good() || !modelFile.good()) {
            std::cerr << "Model or tokens file is missing, aborting the test" << std::endl;
            return;
        }
    }
    sherpa_onnx::cxx::FeatureConfig featConfig;
    featConfig.sample_rate = 16000;
    featConfig.feature_dim = 80;

    sherpa_onnx::cxx::OnlineRecognizerConfig config;
    config.feat_config = featConfig;
    config.model_config.tokens = tokensPath;
    config.model_config.zipformer2_ctc.model = modelPath;
    config.model_config.num_threads = 1;
    config.model_config.provider = "cuda";
    qDebug() << "Creating recognizer...";

    try {
        sherpa_onnx::cxx::OnlineRecognizer recognizer =
            sherpa_onnx::cxx::OnlineRecognizer::Create(config);
        qDebug() << "Recognizer created" ;
    }       
    catch (const std::exception& e) {
        qDebug() << "Exception while creating recognizer: " << e.what();
        return;
    }
    return;
}

int main(int argc, char *argv[])
{
    Application a(argc, argv);

    SingleInstanceGuard guard(AppPaths::dataDir());
    if (!guard.acquireOrNotifyExisting()) {
        return 0;
    }

    MainWin w;
    QObject::connect(&guard, &SingleInstanceGuard::anotherInstanceStarted,
                     &w, &MainWin::showCurrentForm);

    // 缺少必需授权时引导授权（目前只有 macOS）；
    if (PermissionGuideDialog::isNeeded()) {
        auto* guide = new PermissionGuideDialog(&w);
        guide->setAttribute(Qt::WA_DeleteOnClose);
        guide->show();
    }

    return a.exec();
}
    