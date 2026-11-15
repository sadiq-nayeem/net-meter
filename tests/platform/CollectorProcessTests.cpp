#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QProcess>
#include <QUuid>
#include <QtTest>
class CollectorProcessTests:public QObject {
    Q_OBJECT
    QString executable()const{
        return QCoreApplication::applicationDirPath()+"/netmeter"
#ifdef Q_OS_WIN
            ".exe"
#endif
            ;
    }
private slots:
    void rejectsWrongAuthentication(){
        QLocalServer server;QVERIFY(server.listen("NetMeterTest-"+QUuid::createUuid().toString(QUuid::WithoutBraces)));
        const auto secret=QString(64,'a');QProcess child;child.start(executable(),{"--app-collector",server.fullServerName(),secret});QVERIFY(child.waitForStarted(3000));
        QVERIFY(server.waitForNewConnection(5000));auto* socket=server.nextPendingConnection();QVERIFY(socket);QVERIFY(socket->waitForReadyRead(3000));QVERIFY(QJsonDocument::fromJson(socket->readLine()).object().value("hello").toString()==secret);
        socket->write("{\"auth\":\"wrong\",\"index\":1}\n");socket->flush();QVERIFY(child.waitForFinished(5000));QCOMPARE(child.exitStatus(),QProcess::NormalExit);
    }
    void authenticatesAndStopsOnDisconnect(){
        QLocalServer server;QVERIFY(server.listen("NetMeterTest-"+QUuid::createUuid().toString(QUuid::WithoutBraces)));
        const auto secret=QString(64,'b');QProcess child;child.start(executable(),{"--app-collector",server.fullServerName(),secret});QVERIFY(child.waitForStarted(3000));
        QVERIFY(server.waitForNewConnection(5000));auto* socket=server.nextPendingConnection();QVERIFY(socket);QVERIFY(socket->waitForReadyRead(3000));socket->readLine();
        socket->write(QJsonDocument(QJsonObject{{"auth",secret},{"index",0},{"paused",true},{"revision",1},{"interface","test"}}).toJson(QJsonDocument::Compact)+'\n');socket->flush();
        QVERIFY(socket->waitForReadyRead(5000));const auto reply=QJsonDocument::fromJson(socket->readLine()).object();
        QVERIFY2(reply.value("ready").toBool() || !reply.value("error").toString().isEmpty(),"Helper must report readiness or a concrete OS error");
        socket->abort();QVERIFY(child.waitForFinished(10000));QCOMPARE(child.exitStatus(),QProcess::NormalExit);
    }
};
QTEST_GUILESS_MAIN(CollectorProcessTests)
#include "CollectorProcessTests.moc"
