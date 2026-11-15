#include "platform/AppCollectorBackend.h"
#include <QCoreApplication>
#include <QNetworkInterface>
#include <QNetworkDatagram>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUdpSocket>
#include <QtTest>
using namespace netmeter;
class AppCollectorTests:public QObject {
    Q_OBJECT
private slots:
    void metadataAccounting_data(){
        QTest::addColumn<bool>("ipv6");QTest::addColumn<bool>("udp");
        QTest::newRow("tcp4")<<false<<false;QTest::newRow("tcp6")<<true<<false;QTest::newRow("udp4")<<false<<true;QTest::newRow("udp6")<<true<<true;
    }
    void metadataAccounting(){
        QFETCH(bool,ipv6);QFETCH(bool,udp);quint32 index=0;
        for(const auto& nic:QNetworkInterface::allInterfaces())if(nic.flags().testFlag(QNetworkInterface::IsLoopBack))index=nic.index();QVERIFY(index);
        auto collector=makeAppCollectorBackend();
        if(!collector->start(index,QCoreApplication::applicationPid())){
            if(qEnvironmentVariableIsSet("NETMETER_REQUIRE_APP_COLLECTOR"))QFAIL(qPrintable(collector->error()));
            QVERIFY2(collector->permissionRequired() || !collector->error().isEmpty(),"Unavailable collection must explain why");
            QSKIP(qPrintable(collector->error()));
        }
        collector->take();const auto host=ipv6?QHostAddress::LocalHostIPv6:QHostAddress::LocalHost;
        const QByteArray payload(8192,'n');
        if(udp){
            QUdpSocket receiver,sender;QVERIFY(receiver.bind(QHostAddress(host),0));QVERIFY(sender.bind(QHostAddress(host),0));
            for(int n=0;n<8;++n){QCOMPARE(sender.writeDatagram(payload,QHostAddress(host),receiver.localPort()),qint64(payload.size()));QVERIFY(receiver.waitForReadyRead(2000));receiver.receiveDatagram();
                QCOMPARE(receiver.writeDatagram(payload,QHostAddress(host),sender.localPort()),qint64(payload.size()));QVERIFY(sender.waitForReadyRead(2000));sender.receiveDatagram();}
        }else{
            QTcpServer server;QVERIFY(server.listen(QHostAddress(host),0));QTcpSocket client;client.connectToHost(QHostAddress(host),server.serverPort());QVERIFY(client.waitForConnected(2000));QVERIFY(server.waitForNewConnection(2000));
            auto* peer=server.nextPendingConnection();QVERIFY(peer);
            for(int n=0;n<8;++n){QCOMPARE(client.write(payload),qint64(payload.size()));QVERIFY(client.waitForBytesWritten(2000));QVERIFY(peer->waitForReadyRead(2000));peer->readAll();
                QCOMPARE(peer->write(payload),qint64(payload.size()));QVERIFY(peer->waitForBytesWritten(2000));QVERIFY(client.waitForReadyRead(2000));client.readAll();}
        }
        quint64 rx=0,tx=0,identified=0;const auto id=applicationIdentity(QCoreApplication::applicationFilePath());
        for(int n=0;n<15;++n){QTest::qWait(200);const auto data=collector->take();QVERIFY2(data.error.isEmpty(),qPrintable(data.error));for(const auto& row:data.entries){rx+=row.rx;tx+=row.tx;if(row.id==id)identified+=row.rx+row.tx;}if(rx && tx && identified)break;}
        QVERIFY2(rx>0 && tx>0 && identified>0,qPrintable(QString("Expected measured RX/TX and this executable: rx=%1 tx=%2 identified=%3").arg(rx).arg(tx).arg(identified)));
        QVERIFY(collector->selectInterface(0));collector->take();collector->stop();
    }
};
QTEST_GUILESS_MAIN(AppCollectorTests)
#include "AppCollectorTests.moc"
