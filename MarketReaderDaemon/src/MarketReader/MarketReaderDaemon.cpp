// Blade&Soul Market Reader Daemon - application entry point and life cycle.
// Original: MarketReaderDaemon.cpp (RVA 0x62B0..0x6B00), main in Memory.cpp.
#include "../BloodLib/Daemon.h"
#include "../BloodLib/Db.h"
#include "../BloodLib/Log.h"
#include "../BloodLib/Network.h"
#include "../BloodLib/XmlReader.h"
#include "AgentChannel.h"

SOURCE_FILE("MarketReaderDaemon.cpp");

namespace market {

using blood::u16; using blood::u32; using blood::u64;

class MarketReaderDaemon : public blood::Daemon {
public:
    MarketReaderDaemon() : logFile_(NULL), manager_(NULL), serviceWorldId_(0) {
        memset(&xmlApi_, 0, sizeof(xmlApi_));
    }
    ~MarketReaderDaemon() override { shutdown(); }

    const wchar_t* GetServiceName() override { return L"BnS market reader daemon"; }
    const wchar_t* GetLogTag() override { return L"market_readerd"; }
    const wchar_t* GetName() override { return L"Blade&Soul Market Reader Daemon"; }
    const wchar_t* GetDescription() override { return L"Blade&Soul Market Reader Daemon"; }
    int GetTimerInterval() override { return 1000; }
    int GetTimerMaxTime() override { return 30; }
    int GetWorkerThreadCount() override { return 0; }

    bool initLog() override;
    bool initialize() override;
    bool initNetwork() override;
    bool onStart() override;
    void shutdown() override;
    bool reload(const wchar_t* what, int kind) override { return true; }
    bool cooldown() override { return true; }
    void setStatus(int status) override;
    u16 WorldId() const { return serviceWorldId_; }

private:
    blood::XmlReaderApi xmlApi_;
    blood::LogFile* logFile_;
    AgentChannelMgr* manager_;
    u16 serviceWorldId_;
};

void MarketReaderDaemon::setStatus(int status) {
    blood::Console* console = GetConsole();
    if (console) console->SetState(status);
}

bool MarketReaderDaemon::initLog() {
    static const wchar_t* func = L"MarketReaderDaemon::initLog";
    static const wchar_t* tag = L"market readerd";
    if (!blood::XmlReader_Open(&xmlApi_)) {
        LOG(0, 0x66, L"[%s], %s; failed to load config, config:0x%p", tag, func, (void*)NULL);
        return false;
    }
    blood::DaemonConfig* config = new blood::DaemonConfig();
    if (!config->Load(ConfigPath(), &xmlApi_)) {
        LOG(0, 0x66, L"[%s], %s; failed to load config, config:0x%p", tag, func, (void*)config);
        delete config;
        blood::XmlReader_Close(&xmlApi_);
        return false;
    }
    SetConfig(config);
    if (config->RootPath() && config->RootPath()[0]) SetCurrentDirectoryW(config->RootPath());

    const wchar_t* logPath = config->LogPath();
    if (!logPath || !logPath[0]) {
        LOG(0, 0x95, L"[%s], %s; invalid configuration", tag, func);
        return false;
    }
    logFile_ = new blood::LogFile(GetLogTag(), logPath, StartTime(), GetCurrentProcessId());
    blood::Log* log = GetLog();
    blood::LogMedia* consoleMedia = dynamic_cast<blood::LogMedia*>(GetConsole());
    if (log && consoleMedia && !log->AddMedia(consoleMedia)) {
        LOG(0, 0x8c, L"[%s], %s; failed to initialize console media", tag, func);
        return false;
    }
    // The MarketReader original neither puts the config dump in its log file nor in its
    // console window; PrintAll is therefore intentionally not called here.
    if (log && !log->AddMedia(logFile_)) {
        LOG(0, 0x90, L"[%s], %s; failed to initialize log file media", tag, func);
        return false;
    }
    if (config->WorkerThread() < 0 || config->MaxAgentSessionCount() < 0 ||
        config->ServiceWorldId() <= 0 || config->MaxSearchCount() <= 0) {
        LOG(0, 0x95, L"[%s], %s; invalid configuration", tag, func);
        return false;
    }
    serviceWorldId_ = static_cast<u16>(config->ServiceWorldId());
    return true;
}

bool MarketReaderDaemon::initialize() {
    static const wchar_t* func = L"MarketReaderDaemon::initialize";
    static const wchar_t* tag = L"market readerd";
    blood::DaemonConfig* config = GetConfig();
    if (!config) {
        LOG(0, 0xab, L"[%s], %s; cannot execute, error:%d", tag, func, 2);
        return false;
    }
    const wchar_t* certPath = config->CertFile();
    if (!certPath || !certPath[0]) {
        LOG(0, 0xab, L"[%s], %s; cannot execute, error:%d", tag, func, 2);
        return false;
    }
    FILE* file = NULL;
    if (_wfopen_s(&file, certPath, L"rb") != 0 || !file) {
        LOG(0, 0xab, L"[%s], %s; cannot execute, error:%d", tag, func, 3);
        return false;
    }
    char raw[1001];
    size_t read = fread(raw, 1, 1000, file);
    fclose(file);
    raw[read] = 0;
    wchar_t connectionString[1001];
    int converted = MultiByteToWideChar(CP_ACP, 0, raw, static_cast<int>(read), connectionString, 1000);
    connectionString[converted < 0 ? 0 : converted] = 0;
    // The original erases the connection string from its config after reading it.
    if (!blood::Db::Init(connectionString)) {
        LOG(0, 0xbb, L"[%s], %s; failed to initialize db, dbId:%d", tag, func, 1);
        return false;
    }
    LOG(3, 0xbf, L"[%s], %s; daemon initialization success", tag, func);
    return true;
}

bool MarketReaderDaemon::initNetwork() {
    static const wchar_t* func = L"MarketReaderDaemon::initNetwork";
    static const wchar_t* tag = L"market readerd";
    blood::DaemonConfig* config = GetConfig();
    if (!config) {
        LOG(0, 0xc7, L"[%s], %s; config is null, config:0x%p", tag, func, (void*)NULL);
        return false;
    }
    blood::Network* network = blood::Network::Instance();
    if (!network || !network->Initialize(static_cast<u32>(config->WorkerThread()))) {
        LOG(0, 0xcc, L"[%s], %s; failed to initialize network", tag, func);
        return false;
    }
    manager_ = TheAgentChannelMgr();
    if (!network->OpenPort(1, static_cast<u16>(config->ListenPort()), 2, manager_,
                           static_cast<u32>(config->MaxAgentSessionCount()))) {
        LOG(0, 0xd6, L"[%s], %s; failed to open agent port, portId:%u, portNumber:%u",
            tag, func, 1u, static_cast<u32>(config->ListenPort()));
        return false;
    }
    if (!network->StartPort(1)) {
        LOG(0, 0xd6, L"[%s], %s; failed to open agent port, portId:%u, portNumber:%u",
            tag, func, 1u, static_cast<u32>(config->ListenPort()));
        return false;
    }
    LOG(3, 0xd9, L"[%s], %s; opened agent port successfully, portId:%u, portNumber:%u",
        tag, func, 1u, static_cast<u32>(config->ListenPort()));
    LOG(3, 0xdc, L"[%s], %s; network initialization success", tag, func);
    return true;
}

bool MarketReaderDaemon::onStart() {
    LOG(3, 0xe3, L"[%s], %s; service ready", L"market readerd",
        L"MarketReaderDaemon::onStart");
    return true;
}

void MarketReaderDaemon::shutdown() {
    LOG(3, 0xea, L"[%s], %s; service shutdown", L"market readerd",
        L"MarketReaderDaemon::shutdown");
    blood::Network* network = blood::Network::Instance();
    if (network) {
        network->StopPort(1);
        network->Finalize();
    }
    blood::Db::CloseAll(0);
    delete logFile_;
    logFile_ = NULL;
    blood::XmlReader_Close(&xmlApi_);
}

} // namespace market

int wmain(int argc, wchar_t** argv) {
    market::MarketReaderDaemon* daemon = new market::MarketReaderDaemon();
    for (int i = 1; i < argc; ++i) {
        if (argv[i] && _wcsicmp(argv[i], L"--version") == 0) {
            wprintf(L"%s\n", daemon->GetName());
            wprintf(L"%s %s %s / PlatformBinary server %s\n", L"MarketReaderDaemon", L"service",
                    daemon->Version(), L"0.0.210.359");
            wprintf(L"packet market reader %d.0\n", 11);
            wprintf(L"packet economy-common %d.0\n", 10);
            wprintf(L"lib xmlreader %s.0\n", L"13");
            return 0;
        }
    }
    return blood::DaemonMain(daemon, argc, argv);
}
