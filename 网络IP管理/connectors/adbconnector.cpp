#include "adbconnector.h"
#include <QRegularExpression>
#include <QDebug>
#include <QTimer>

ADBConnector::ADBConnector(QObject *parent)
    : QObject(parent) {}

// ========================== 同步执行 ==========================
QString ADBConnector::runSync(const QString &program, const QStringList &args, int timeoutMs)
{
    QProcess proc;
    proc.start(program, args);
    if (!proc.waitForFinished(timeoutMs))
        return {};
    return QString::fromUtf8(proc.readAllStandardOutput());
}

// ========================== 异步执行 ==========================
void ADBConnector::runAsync(const QString &program, const QStringList &args,
                              std::function<void(int, const QString &, const QString &)> callback,
                              int timeoutMs)
{
    auto *proc = new QProcess(this);

    QObject::connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                     this, [proc, callback](int exitCode, QProcess::ExitStatus) {
        QString out = QString::fromUtf8(proc->readAllStandardOutput());
        QString err = QString::fromUtf8(proc->readAllStandardError());
        if (callback)
            callback(exitCode, out, err);
        proc->deleteLater();
    });

    // 超时
    QTimer::singleShot(timeoutMs, proc, [proc]() {
        if (proc->state() != QProcess::NotRunning) {
            proc->kill();
        }
    });

    proc->start(program, args);
}

// ========================== 发现设备 ==========================
void ADBConnector::listDevices(std::function<void(const QList<DiscoveredDevice> &)> callback)
{
    QString output = runSync(QStringLiteral("adb"), { QStringLiteral("devices"), QStringLiteral("-l") }, 3000);
    if (output.isEmpty()) {
        if (callback) callback({});
        return;
    }

    QList<DiscoveredDevice> devices;
    static const QRegularExpression re(
        R"(^(\S+)\s+device\s+usb:(\S+)\s+product:(\S+)\s+model:(\S+)\s+device:(\S+)\s+transport_id:(\d+))",
        QRegularExpression::MultilineOption);

    for (auto &match : re.globalMatch(output)) {
        DiscoveredDevice d;
        d.serial      = match.captured(1).trimmed();
        d.usbPort     = match.captured(2).trimmed();
        d.product     = match.captured(3).trimmed();
        d.model       = match.captured(4).trimmed().replace(QLatin1Char('_'), QLatin1Char(' '));
        d.transportId = match.captured(5).trimmed();
        d.authorized  = true;
        devices.append(d);
    }

    // 也匹配简化的 "serial device" 格式（可能没有完整 usb/product/model 字段）
    if (devices.isEmpty()) {
        static const QRegularExpression re2(
            R"(^(\S+)\s+device)",
            QRegularExpression::MultilineOption);
        for (auto &match : re2.globalMatch(output)) {
            DiscoveredDevice d;
            d.serial  = match.captured(1).trimmed();
            devices.append(d);
        }
    }

    if (callback) callback(devices);
}

// ========================== 信息采集 ==========================
void ADBConnector::collectHardwareInfo(const QString &serial,
                                        std::function<void(const HardwareInfo &)> callback)
{
    // 一次执行多条命令，减少 adb 往返
    QString cmd = QStringLiteral(
        "cat /proc/cpuinfo; "
        "echo '---DTMODEL---'; cat /proc/device-tree/model 2>/dev/null | tr '\\0' ' '; "
        "echo '---DTCOMPAT---'; cat /proc/device-tree/compatible 2>/dev/null | tr '\\0' ' '");

    runAsync(QStringLiteral("adb"), { QStringLiteral("-s"), serial, QStringLiteral("shell"), cmd },
             [callback](int /*ec*/, const QString &out, const QString &) {
        HardwareInfo hw;
        if (out.isEmpty()) { if (callback) callback(hw); return; }

        QStringList parts = out.split(QRegularExpression(R"(---(DTMODEL|DTCOMPAT)---)"));
        // parts[0] = cpuinfo, parts[1] = dtmodel, parts[2] = dtcompat
        QString cpuInfo   = parts.value(0);
        QString dtModel   = parts.value(1).trimmed();
        QString dtCompat  = parts.value(2).trimmed();

        // 从 cpuinfo 解析
        static const QRegularExpression reHardware(R"(^Hardware\s*:\s*(.+))", QRegularExpression::MultilineOption);
        static const QRegularExpression reCpuModel(R"(^model name\s*:\s*(.+))", QRegularExpression::MultilineOption);
        static const QRegularExpression reSerial(R"(^Serial\s*:\s*(.+))", QRegularExpression::MultilineOption);
        static const QRegularExpression reProcessor(R"(^processor\s*:\s*(\d+))", QRegularExpression::MultilineOption);

        auto m = reHardware.match(cpuInfo);
        if (m.hasMatch()) hw.model = m.captured(1).trimmed();

        m = reCpuModel.match(cpuInfo);
        if (m.hasMatch()) hw.chipArch = m.captured(1).trimmed().simplified();

        m = reSerial.match(cpuInfo);
        if (m.hasMatch()) hw.serialNumber = m.captured(1).trimmed();

        hw.cpuCores = cpuInfo.count(reProcessor);
        if (hw.cpuCores == 0) hw.cpuCores = 1;

        // /proc/device-tree/model 更精确（如 "Luckfox Pico Plus"）
        if (!dtModel.isEmpty())
            hw.model = dtModel;
        // compatible 用于提取芯片型号
        hw.compatible = dtCompat;

        if (callback) callback(hw);
    });
}

void ADBConnector::collectNetworkInfo(const QString &serial,
                                       std::function<void(const NetworkInfo &)> callback)
{
    QString cmd = QStringLiteral(
        "ip addr show; "
        "echo '---ROUTE---'; ip route | grep default; "
        "echo '---MAC---'; cat /sys/class/net/eth0/address 2>/dev/null; "
        "cat /sys/class/net/wlan0/address 2>/dev/null; "
        "cat /sys/class/net/usb0/address 2>/dev/null");

    runAsync(QStringLiteral("adb"), { QStringLiteral("-s"), serial, QStringLiteral("shell"), cmd },
             [callback](int /*ec*/, const QString &out, const QString &) {
        if (out.isEmpty()) { if (callback) callback({}); return; }
        if (callback) callback(parseIpInfo(out));
    });
}

void ADBConnector::collectRuntimeStatus(const QString &serial,
                                         std::function<void(const RuntimeStatus &)> callback)
{
    // 全部走 /proc 标准接口（适配所有 Linux 板子）
    QString cmd = QStringLiteral(
        "cat /proc/uptime; echo '---MEM---'; cat /proc/meminfo | head -2; "
        "echo '---CPU---'; cat /proc/stat | head -1; sleep 0.3; cat /proc/stat | head -1");

    runAsync(QStringLiteral("adb"), { QStringLiteral("-s"), serial, QStringLiteral("shell"), cmd },
             [callback](int ec, const QString &out, const QString &) {
        RuntimeStatus st;
        if (ec != 0 || out.isEmpty()) { if (callback) callback(st); return; }
        st = parseRuntime(out);
        st.online = true;
        st.lastSeen = QDateTime::currentDateTime();
        if (callback) callback(st);
    });
}

// ---- 一步采集全部 ----
void ADBConnector::collectAll(const QString &serial,
                               std::function<void(const HardwareInfo &, const NetworkInfo &, const RuntimeStatus &)> callback)
{
    collectHardwareInfo(serial, [this, serial, callback](const HardwareInfo &hw) {
        collectNetworkInfo(serial, [this, serial, hw, callback](const NetworkInfo &net) {
            collectRuntimeStatus(serial, [hw, net, callback](const RuntimeStatus &rt) {
                if (callback) callback(hw, net, rt);
            });
        });
    });
}

// ========================== 板子用途文件写入 ==========================
void ADBConnector::writeBoardInfo(const QString &serial, const QList<CustomField> &fields,
                                   std::function<void(bool)> callback)
{
    QString content;
    for (const auto &f : fields)
        content += f.key + QStringLiteral("=") + f.value + QStringLiteral("\n");

    QString b64 = content.toUtf8().toBase64();
    QString cmd = QStringLiteral("echo '%1' | base64 -d > /usr/bin/board_info").arg(b64);
    QString ip = serial.contains(QLatin1Char(':')) ? serial.split(QLatin1Char(':')).first() : serial;

    // 先 adb connect，再写
    runAsync(QStringLiteral("adb"), { QStringLiteral("connect"), ip },
             [this, serial, cmd, callback](int, const QString &, const QString &) {
        runAsync(QStringLiteral("adb"), { QStringLiteral("-s"), serial, QStringLiteral("shell"), cmd },
                 [callback](int ec, const QString &, const QString &) {
            if (callback) callback(ec == 0);
        }, 3000);
    }, 2000);
}

// ========================== 网络扫描 ==========================
void ADBConnector::scanNetwork(std::function<void(const QList<DiscoveredDevice> &)> callback)
{
    // 1. 获取本机所有网卡所在的子网（非 lo）
    QString raw = runSync(QStringLiteral("sh"), { QStringLiteral("-c"),
        QStringLiteral("ip -o addr show | grep -v ' lo ' | grep 'inet ' | awk '{print $4}' | cut -d. -f1-3 | sort -u") }, 2000).trimmed();

    if (raw.isEmpty()) {
        if (callback) callback({});
        return;
    }

    // 2. ping sweep 所有子网
    QStringList subnets = raw.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    QString sweepCmd;
    for (const auto &sn : subnets)
        sweepCmd += QStringLiteral(
            "for i in $(seq 1 254); do "
            "ping -c 1 -W 1 %1.$i >/dev/null 2>&1 && echo %1.$i & "
            "[ $((i % 50)) -eq 0 ] && wait; "
            "done; wait; ").arg(sn.trimmed());

    runAsync(QStringLiteral("sh"), { QStringLiteral("-c"), sweepCmd },
             [this, callback](int /*ec*/, const QString &out, const QString &) {
        QStringList ips = out.trimmed().split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        if (ips.isEmpty()) { if (callback) callback({}); return; }

        // 3. 对每个可达 IP 尝试 adb connect
        struct NetState { int remaining; QList<DiscoveredDevice> devices; };
        auto state = std::make_shared<NetState>();
        state->remaining = ips.size();

        for (const auto &ip : ips) {
            QString target = ip.trimmed();
            runAsync(QStringLiteral("adb"), { QStringLiteral("connect"), target },
                     [state, target, callback](int /*ec*/, const QString &out2, const QString &) {
                state->remaining--;
                if (out2.contains(QStringLiteral("connected")) || out2.contains(QStringLiteral("already"))) {
                    DiscoveredDevice d;
                    d.serial = target + QStringLiteral(":5555");
                    d.usbPort = QStringLiteral("tcp");
                    d.model   = target;  // 显示 IP 方便识别
                    state->devices.append(d);
                }
                if (state->remaining <= 0) {
                    if (callback) callback(state->devices);
                }
            }, 3000);
        }
    }, 15000);
}

// ========================== 板子用途文件 ==========================
void ADBConnector::readBoardInfo(const QString &serial,
                                  std::function<void(const QList<CustomField> &)> callback)
{
    runAsync(QStringLiteral("adb"), { QStringLiteral("-s"), serial, QStringLiteral("shell"),
             QStringLiteral("cat /usr/bin/board_info 2>/dev/null") },
             [callback](int /*ec*/, const QString &out, const QString &) {
        QList<CustomField> fields;
        QStringList lines = out.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        for (const auto &line : lines) {
            QString trimmed = line.trimmed();
            if (trimmed.isEmpty() || trimmed.startsWith(QLatin1Char('#')))
                continue;
            int eqIdx = trimmed.indexOf(QLatin1Char('='));
            if (eqIdx > 0)
                fields.append({ trimmed.left(eqIdx).trimmed(), trimmed.mid(eqIdx + 1).trimmed() });
        }
        if (callback) callback(fields);
    }, 2000);
}

// ========================== 网络配置写入板子 ==========================
void ADBConnector::applyNetworkConfig(const QString &serial, const NetworkInfo &net,
                                       std::function<void(bool, const QString &)> callback)
{
    qDebug() << "[IP] start, serial:" << serial << "ip:" << net.ipAddress << "mask:" << net.subnetMask;

    // 写 interfaces + S99static（echo 逐行写入，已验证可行）
    QString cmd = QStringLiteral(
        "echo '# auto-generated by ipmanager' > /etc/network/interfaces && "
        "echo 'auto lo' >> /etc/network/interfaces && "
        "echo 'iface lo inet loopback' >> /etc/network/interfaces && "
        "echo '' >> /etc/network/interfaces && "
        "echo 'auto eth0' >> /etc/network/interfaces && "
        "echo 'iface eth0 inet static' >> /etc/network/interfaces && "
        "echo '    address %1' >> /etc/network/interfaces && "
        "echo '    netmask %2' >> /etc/network/interfaces")
        .arg(net.ipAddress, net.subnetMask);

    if (!net.gateway.isEmpty())
        cmd += QStringLiteral(" && echo '    gateway %1' >> /etc/network/interfaces").arg(net.gateway);

    // S99static：用 base64 写入（因为有 $1 等特殊字符）
    QString s99 = QStringLiteral(
        "#!/bin/sh\n\n"
        "case $1 in\n"
        "        start)\n"
        "                ifconfig eth0 %1 netmask %2\n")
        .arg(net.ipAddress, net.subnetMask);
    if (!net.gateway.isEmpty())
        s99 += QStringLiteral("                route add default gw %1\n").arg(net.gateway);
    s99 += QStringLiteral(
        "                echo \"nameserver 114.114.114.114\" > /etc/resolv.conf\n"
        "                ;;\n"
        "        stop)\n"
        "                ;;\n"
        "        *)\n"
        "                exit 1\n"
        "                ;;\n"
        "esac\n");

    cmd += QStringLiteral(" && echo '%1' | base64 -d > /etc/init.d/S99static"
                          " && chmod +x /etc/init.d/S99static"
                          " && echo PERSIST_OK")
               .arg(QString(s99.toUtf8().toBase64()));

    // 运行时切 IP：直接执行（ADB 会断但命令先跑完）
    cmd += QStringLiteral(" && ifconfig eth0 %1 netmask %2 && ifconfig eth0 up")
        .arg(net.ipAddress, net.subnetMask);
    if (!net.gateway.isEmpty())
        cmd += QStringLiteral(" && route add default gw %1").arg(net.gateway);

    runAsync(QStringLiteral("adb"), { QStringLiteral("-s"), serial, QStringLiteral("shell"), cmd },
             [callback, ip = net.ipAddress](int /*ec*/, const QString &out, const QString &) {
        qDebug() << "[IP] adb shell done, persisted:" << out.contains("PERSIST_OK");
        // 等 2 秒让 IP 生效，然后 adb connect 重连
        QTimer::singleShot(2000, nullptr, [callback, ip]() {
            QProcess adbConn;
            adbConn.start(QStringLiteral("adb"), { QStringLiteral("connect"), ip });
            adbConn.waitForFinished(3000);
            QString connOut = adbConn.readAllStandardOutput();
            bool reconnected = connOut.contains(QStringLiteral("connected"))
                            || connOut.contains(QStringLiteral("already"));
            QString msg = reconnected
                ? QStringLiteral("IP 已应用并重连 %1").arg(ip)
                : QStringLiteral("文件已写入, 重连 %1 失败, 请稍后扫描").arg(ip);
            if (callback) callback(reconnected, msg);
        });
    }, 5000);
}

// ========================== 解析函数 ==========================
NetworkInfo ADBConnector::parseIpInfo(const QString &output)
{
    NetworkInfo net;
    QStringList sections = output.split(QRegularExpression(R"(---(ROUTE|MAC)---)"));
    QString ipSection   = sections.value(0);
    QString routeSection = sections.value(1);
    QString macSection  = sections.value(2);

    static const QRegularExpression reIface(R"(^\d+:\s+(\S+):)", QRegularExpression::MultilineOption);
    static const QRegularExpression reInet(R"(inet\s+(\d+\.\d+\.\d+\.\d+)\/(\d+))");

    // 只取物理网口 IP，跳过 lo/usb 等
    QRegularExpressionMatchIterator it = reInet.globalMatch(ipSection);
    while (it.hasNext()) {
        auto m = it.next();
        QString ip = m.captured(1);
        // 跳过 loopback 和 link-local
        if (ip.startsWith(QLatin1String("127.")) || ip.startsWith(QLatin1String("169.254.")))
            continue;
        // 往前找网卡名，跳过 usb
        int pos = m.capturedStart();
        auto im = reIface.globalMatch(ipSection.left(pos));
        QString lastIface;
        while (im.hasNext()) lastIface = im.next().captured(1);
        if (lastIface.startsWith(QLatin1String("usb")))
            continue;
        net.ipAddress = ip;
        net.interfaceName = lastIface;
        int prefix = m.captured(2).toInt();
        if (prefix > 0 && prefix <= 32) {
            quint32 mask = 0xFFFFFFFF << (32 - prefix);
            net.subnetMask = QStringLiteral("%1.%2.%3.%4")
                .arg((mask >> 24) & 0xFF).arg((mask >> 16) & 0xFF)
                .arg((mask >> 8) & 0xFF).arg(mask & 0xFF);
        }
        break;
    }

    // --- 网关 ---
    static const QRegularExpression reDefault(R"(default\s+via\s+(\d+\.\d+\.\d+\.\d+))");
    auto rm = reDefault.match(routeSection);
    if (rm.hasMatch())
        net.gateway = rm.captured(1);

    // --- MAC 地址（取第一个非空行） ---
    static const QRegularExpression reMac(R"(^([0-9a-fA-F]{2}(?::[0-9a-fA-F]{2}){5}))", QRegularExpression::MultilineOption);
    auto mm = reMac.match(macSection);
    if (mm.hasMatch())
        net.macAddress = mm.captured(1).toLower();

    return net;
}

RuntimeStatus ADBConnector::parseRuntime(const QString &raw)
{
    RuntimeStatus st;
    QStringList parts = raw.split(QRegularExpression(R"(---\w+---)"));
    QString uptimeRaw = parts.value(0);
    QString memRaw    = parts.value(1);
    QString cpuRaw    = parts.value(2);

    // === /proc/uptime ===
    QStringList up = uptimeRaw.trimmed().split(QLatin1Char(' '));
    if (up.size() >= 1) {
        int totalSecs = static_cast<int>(up[0].toDouble());
        if (totalSecs < 0) totalSecs = 0;
        st.baseUptimeSecs = totalSecs;
        int d = totalSecs / 86400, h = (totalSecs % 86400) / 3600;
        int m = (totalSecs % 3600) / 60, s = totalSecs % 60;
        st.uptime = d > 0
            ? QStringLiteral("%1天 %2:%3:%4").arg(d).arg(h,2,10,QChar('0')).arg(m,2,10,QChar('0')).arg(s,2,10,QChar('0'))
            : QStringLiteral("%1:%2:%3").arg(h,2,10,QChar('0')).arg(m,2,10,QChar('0')).arg(s,2,10,QChar('0'));
    }

    // === /proc/meminfo ===
    static const QRegularExpression reMemTotal(R"(MemTotal:\s+(\d+))");
    static const QRegularExpression reMemAvail(R"(MemAvailable:\s+(\d+))");
    static const QRegularExpression reMemFree(R"(MemFree:\s+(\d+))");
    auto mt = reMemTotal.match(memRaw);
    if (mt.hasMatch()) {
        double total = mt.captured(1).toDouble();
        double free = 0;
        // MemAvailable (Linux 3.14+) 优先，否则用 MemFree
        auto ma = reMemAvail.match(memRaw);
        if (ma.hasMatch()) free = ma.captured(1).toDouble();
        else {
            auto mf = reMemFree.match(memRaw);
            if (mf.hasMatch()) free = mf.captured(1).toDouble();
        }
        if (total > 0 && free >= 0)
            st.memoryUsage = ((total - free) / total) * 100.0;
    }

    // === /proc/stat 两次采样算 CPU% ===
    QStringList cpuLines = cpuRaw.trimmed().split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    if (cpuLines.size() >= 2) {
        auto parseStat = [](const QString &line) -> QPair<quint64, quint64> {
            QStringList f = line.split(QRegularExpression(R"(\s+)"), Qt::SkipEmptyParts);
            if (f.size() < 8) return {0, 0};
            // cpu  user nice system idle iowait irq softirq
            quint64 idle = f[4].toULongLong() + f[5].toULongLong();
            quint64 total = f[1].toULongLong() + f[2].toULongLong() + f[3].toULongLong()
                          + idle + f[6].toULongLong() + f[7].toULongLong();
            return {total, idle};
        };
        auto [t1, i1] = parseStat(cpuLines[0]);
        auto [t2, i2] = parseStat(cpuLines[1]);
        quint64 dt = t2 - t1, di = i2 - i1;
        if (dt > 0) st.cpuUsage = (static_cast<double>(dt - di) / dt) * 100.0;
    }

    qDebug() << "[Runtime] cpu:" << st.cpuUsage << "mem:" << st.memoryUsage << "uptime:" << st.uptime;
    return st;
}
