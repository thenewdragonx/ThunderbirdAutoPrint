#include <QCoreApplication>
#include <QProcess>
#include <QTextStream>
#include <QStringConverter>
#include <QSettings>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QCryptographicHash>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QDir>
#include <QSaveFile>
#include <QFileInfo>
#include <QFile>
#include <iostream>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QLockFile>
#include <QDateTime>
#include <QDirIterator>
#include <cstdint>
#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#include <winspool.h>
#include <objbase.h>
#include <fcntl.h>
#include <io.h>
#endif
static void reply(bool ok, QString error={}, QString status={}, QJsonObject extra={}) {
 extra.insert("ok",ok);extra.insert("error",error);extra.insert("status",status);auto b=QJsonDocument(extra).toJson(QJsonDocument::Compact);
 uint32_t n=uint32_t(b.size()); std::cout.write(reinterpret_cast<const char*>(&n),4);std::cout.write(b.constData(),b.size());std::cout.flush();
}
static bool state(QSqlDatabase db,const QString &id,const QString &status,const QString &error={}) {
 QSqlQuery q(db);q.prepare("UPDATE jobs SET status=?, error=? WHERE id=?");q.addBindValue(status);q.addBindValue(error.isNull()?QString(""):error);q.addBindValue(id);return q.exec();
}
static void logLine(const QString &message){
 const auto dir=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
 QDir().mkpath(dir); QFile f(dir+"/autoprint-debug.log");
 if(f.open(QIODevice::Append|QIODevice::Text)){QTextStream out(&f);out.setEncoding(QStringConverter::Utf8);out<<QDateTime::currentDateTime().toString(Qt::ISODate)<<" "<<message<<"\n";}
}
static QString drain(QSqlDatabase db, const QString &onlyId = {}){
 QSqlQuery q(db);q.prepare(onlyId.isEmpty()?"SELECT id,path FROM jobs WHERE status='queued' ORDER BY created,id LIMIT 1":"SELECT id,path FROM jobs WHERE status='queued' AND id=?"); if(!onlyId.isEmpty())q.addBindValue(onlyId); if(!q.exec()){logLine("Queue query failed: "+q.lastError().text());return "database-error";}
 if(!q.next()){logLine("Queue idle");return "idle";}const auto id=q.value(0).toString();const auto path=QDir::toNativeSeparators(q.value(1).toString());q.finish();
 DWORD count=0;GetDefaultPrinterW(nullptr,&count);if(!count){logLine("No default printer");return "no-printer";}
 logLine("Dispatch path: "+path);
 if(!QFileInfo(path).isFile()){state(db,id,"failed","Missing staged file");return "failed";}
 if(!state(db,id,"dispatching"))return "database-error";
 QProcess worker; worker.setProgram(QCoreApplication::applicationFilePath());worker.setArguments({"--print-worker",path});worker.start();
 if(!worker.waitForStarted(3000)){state(db,id,"queued","Worker could not start");return "worker-error";}
 if(!worker.waitForFinished(20000)){worker.kill();worker.waitForFinished(2000);state(db,id,"uncertain","Shell timeout; check printer manually");return "uncertain";}
 logLine(QString("Worker exit=%1 stderr=%2").arg(worker.exitCode()).arg(QString::fromUtf8(worker.readAllStandardError())));
 const bool sent=worker.exitStatus()==QProcess::NormalExit&&worker.exitCode()==0;
 const QString status=sent?"submitted":"uncertain";
 if(!state(db,id,status,sent?QString():QString("Worker exit %1; see autoprint-debug.log").arg(worker.exitCode())))return "database-error";return status;
}
static int printWorker(const QString &path){
 const QFileInfo file(path); if(!file.isFile()||!file.isReadable()){logLine("Missing or unreadable: "+path);return 4;}
 const auto com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED|COINIT_DISABLE_OLE1DDE);
 if(FAILED(com)){logLine(QString("COM HRESULT=%1").arg(qulonglong(static_cast<unsigned long>(com)),0,16));return 2;}
 const auto wide=QDir::toNativeSeparators(file.absoluteFilePath()).toStdWString();
 const auto cwd=QDir::toNativeSeparators(file.absolutePath()).toStdWString();
 SHELLEXECUTEINFOW info{};info.cbSize=sizeof(info);
 info.fMask=SEE_MASK_FLAG_NO_UI|SEE_MASK_NOASYNC|SEE_MASK_NOCLOSEPROCESS;
 info.lpVerb=L"print";info.lpFile=wide.c_str();info.lpDirectory=cwd.c_str();info.nShow=SW_SHOWNORMAL;
 SetLastError(0);const BOOL sent=ShellExecuteExW(&info);const DWORD code=sent?0:GetLastError();
 logLine(QString("Shell accepted=%1 error=%2 path=%3").arg(int(sent)).arg(code).arg(file.absoluteFilePath()));
 if(info.hProcess){const DWORD wait=WaitForSingleObject(info.hProcess,5000);DWORD exitCode=0;GetExitCodeProcess(info.hProcess,&exitCode);logLine(QString("Process wait=%1 exit=%2").arg(wait).arg(exitCode));CloseHandle(info.hProcess);}
 else logLine("No process handle returned");
 CoUninitialize();if(!sent)std::cerr<<"Shell error "<<code;return sent?0:3;
}

int main(int argc,char**argv){
#ifdef _WIN32
 _setmode(_fileno(stdin),_O_BINARY);_setmode(_fileno(stdout),_O_BINARY);
#endif
 QCoreApplication app(argc,argv);app.setOrganizationName("LabFT");app.setApplicationName("AutoPrintEngine");
 if(app.arguments().size()==3&&(app.arguments().at(1)=="--print-worker"||app.arguments().at(1)=="--diagnostic-print"))return printWorker(app.arguments().at(2));
 QSettings settings; int storageMiB=qBound(64,settings.value("storageMiB",512).toInt(),4096);int retentionDays=qBound(1,settings.value("retentionDays",7).toInt(),90);
 constexpr int limit=10*1024*1024; QByteArray data;QString hash,ext;int expected=0;bool active=false;
 const QString root=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)+"/staging";
 if(!QDir().mkpath(root))return 3;
 QLockFile lock(root+"/engine.lock");lock.setStaleLockTime(0);if(!lock.tryLock(1000))return 4;
 auto db=QSqlDatabase::addDatabase("QSQLITE");db.setDatabaseName(root+"/../queue.sqlite");if(!db.open())return 5;
 QSqlQuery init(db);if(!init.exec("PRAGMA synchronous=FULL")||!init.exec("CREATE TABLE IF NOT EXISTS jobs(id TEXT PRIMARY KEY,path TEXT NOT NULL,status TEXT NOT NULL,created INTEGER NOT NULL,error TEXT NOT NULL DEFAULT '')")||!init.exec("UPDATE jobs SET status='uncertain' WHERE status='dispatching'"))return 6;
 // Retain submitted files for seven days; uncertain jobs require manual review.
 if(init.exec(QString("SELECT path FROM jobs WHERE status='submitted' AND created < strftime('%s','now')-%1").arg(retentionDays*86400))){while(init.next())QFile::remove(init.value(0).toString());}init.finish();
 for(;;){uint32_t n=0;if(!std::cin.read(reinterpret_cast<char*>(&n),4))break;if(!n||n>256*1024)return 2;QByteArray raw(int(n),'\0');if(!std::cin.read(raw.data(),n))return 2;
 QJsonParseError err;auto doc=QJsonDocument::fromJson(raw,&err);if(err.error!=QJsonParseError::NoError||!doc.isObject()){reply(false,"Invalid JSON");continue;}auto o=doc.object();auto op=o.value("op").toString(); if(op!="chunk")logLine("RC2 native op="+op);
 if(op=="begin") {active=false;data.clear();expected=o.value("size").toInt();hash=o.value("hash").toString();ext=QFileInfo(o.value("name").toString()).suffix().toLower();if(ext=="jpg")ext="jpeg";if(ext=="tif")ext="tiff";
 if(expected<=0||expected>limit||!QRegularExpression("^[a-f0-9]{64}$").match(hash).hasMatch()||!QStringList{"pdf","jpeg","png","tiff","txt","bmp","rtf","doc","docx","xls","xlsx","ppt","pptx","odt","ods","odp","csv"}.contains(ext)){reply(false,"Invalid metadata");continue;}active=true;reply(true);
 }else if(op=="chunk"&&active){auto decoded=QByteArray::fromBase64Encoding(o.value("data").toString().toLatin1(),QByteArray::AbortOnBase64DecodingErrors);if(!decoded||decoded.decoded.isEmpty()||decoded.decoded.size()>65536||data.size()+decoded.decoded.size()>expected){active=false;data.clear();reply(false,"Invalid chunk");continue;}data+=decoded.decoded;reply(true);
 }else if(op=="commit"&&active){active=false;if(data.size()!=expected||QString::fromLatin1(QCryptographicHash::hash(data,QCryptographicHash::Sha256).toHex())!=hash){data.clear();reply(false,"Integrity failure");continue;}
 bool valid=(ext=="pdf"&&data.startsWith("%PDF-"))||(ext=="jpeg"&&data.startsWith(QByteArray::fromHex("ffd8ff")))||(ext=="png"&&data.startsWith(QByteArray::fromHex("89504e470d0a1a0a")))||(ext=="tiff"&&(data.startsWith(QByteArray::fromHex("49492a00"))||data.startsWith(QByteArray::fromHex("4d4d002a"))))||((ext=="txt"||ext=="csv")&&!data.contains('\0'))||(ext=="bmp"&&data.startsWith("BM"))||(ext=="rtf"&&data.startsWith("{\\rtf"))||(QStringList{"doc","xls","ppt"}.contains(ext)&&data.startsWith(QByteArray::fromHex("d0cf11e0a1b11ae1")))||(QStringList{"docx","xlsx","pptx","odt","ods","odp"}.contains(ext)&&data.startsWith(QByteArray::fromHex("504b0304")));
 if(!valid||!QDir().mkpath(root)){data.clear();reply(false,"Invalid signature or staging directory");continue;}QSqlQuery existing(db);existing.prepare("SELECT status FROM jobs WHERE id=?");existing.addBindValue(hash+"."+ext);if(!existing.exec()){reply(false,"Database lookup failed");continue;}if(existing.next()){data.clear();reply(true,{},existing.value(0).toString());continue;}
 qint64 used=0;QDirIterator it(root,QDir::Files|QDir::Hidden);while(it.hasNext()){it.next();used+=it.fileInfo().size();}if(used+data.size()>qint64(storageMiB)*1024*1024){data.clear();reply(false,"Storage limit reached");continue;}
 QSaveFile file(root+"/"+hash+"."+ext);bool ok=file.open(QIODevice::WriteOnly)&&file.write(data)==data.size()&&file.commit();data.clear();if(!ok){reply(false,"Staging failed");continue;}
 QSqlQuery q(db); q.prepare("INSERT OR IGNORE INTO jobs(id,path,status,created) VALUES(?,?,'queued',?)"); q.addBindValue(hash+"."+ext);q.addBindValue(root+"/"+hash+"."+ext);q.addBindValue(QDateTime::currentSecsSinceEpoch());
 if(!q.exec()){reply(false,"Database insert failed");continue;} reply(true,{},"queued");
 }else if(op=="configure") {
 const int mb=o.value("storageMiB").toInt(),days=o.value("retentionDays").toInt();if(mb<64||mb>4096||days<1||days>90){reply(false,"Invalid storage settings");continue;}
 settings.setValue("storageMiB",mb);settings.setValue("retentionDays",days);settings.sync();if(settings.status()!=QSettings::NoError){reply(false,"Settings write failed");continue;}storageMiB=mb;retentionDays=days;reply(true);
 }else if(op=="inspect") {
 QJsonArray jobs; QSqlQuery q(db);if(!q.exec("SELECT id,status,created,error FROM jobs ORDER BY created DESC,id LIMIT 100")){reply(false,"Database query failed");continue;}
 while(q.next())jobs.append(QJsonObject{{"id",q.value(0).toString()},{"status",q.value(1).toString()},{"created",q.value(2).toLongLong()},{"error",q.value(3).toString()}});
 DWORD count=0;GetDefaultPrinterW(nullptr,&count);QString printer;if(count){std::wstring buf(count,L'\0');if(GetDefaultPrinterW(buf.data(),&count))printer=QString::fromWCharArray(buf.c_str());}
 reply(true,{}, {}, QJsonObject{{"jobs",jobs},{"printer",printer},{"storageMiB",storageMiB},{"retentionDays",retentionDays}});
 }else if(op=="requeue") {
 const auto id=o.value("id").toString();QSqlQuery q(db);q.prepare("SELECT path FROM jobs WHERE id=? AND status IN ('failed','uncertain','submitted')");q.addBindValue(id);
 if(!q.exec()||!q.next()||!QFileInfo::exists(q.value(0).toString())){reply(false,"Job or retained file unavailable");continue;}q.finish();if(!state(db,id,"queued")){reply(false,"Database update failed");continue;}reply(true,{},"queued");
 }else if(op=="test-print") {
 const QByteArray text("Thunderbird AutoPrint - Windows test page\r\n");
 const QString id=QString::fromLatin1(QCryptographicHash::hash(text+QByteArray::number(QDateTime::currentMSecsSinceEpoch()),QCryptographicHash::Sha256).toHex())+".txt";
 const QString path=root+"/"+id; QSaveFile file(path);
 if(!file.open(QIODevice::WriteOnly)||file.write(text)!=text.size()||!file.commit()){reply(false,"Test file write failed");continue;}
 QSqlQuery q(db);q.prepare("INSERT INTO jobs(id,path,status,created) VALUES(?,?,'queued',?)");q.addBindValue(id);q.addBindValue(path);q.addBindValue(QDateTime::currentSecsSinceEpoch());
 if(!q.exec()){QFile::remove(path);reply(false,"Test queue insert failed");continue;}logLine("Test queued id="+id); if(o.value("dispatch").toBool()){const auto result=drain(db,id);logLine("Test dispatch result="+result);reply(true,{},result,QJsonObject{{"id",id}});}else reply(true,{},"queued",QJsonObject{{"id",id}});
 }else if(op=="drain") {const auto result=drain(db);logLine("Drain result="+result);reply(true,{},result);
 }else reply(false,"Unexpected operation");
 }
}
