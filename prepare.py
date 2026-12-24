# SPDX-License-Identifier: GPL-3.0-or-later
"""Apply iOS adaptations to the exact upstream checkout. Fail if an anchor moved."""
from pathlib import Path
from shutil import copyfile
src=Path("vendor/upstream/src")
def replace(path,before,after):
    f=src/path
    s=f.read_text(encoding='utf8')
    assert s.count(before)==1,(path,before)
    f.write_text(s.replace(before,after),encoding='utf8')
def inject(path):
    f=src/path
    f.write_text('#include "Mobile.h"\n'+f.read_text(encoding='utf8'),encoding='utf8')
cm=(src/'CMakeLists.txt').read_text(encoding='utf8')
spine=cm[cm.index('  set(SPINE_PLUGIN_SRCS'):cm.index('  # SoLoud')]
spine=spine.replace('$'+'{PROJECT_SOURCE_DIR}/src','$'+'{FK}').replace('FreeKill','FKProbe')
spine=spine.replace('list(APPEND freekill_EXESRCS','target_sources(FKProbe PRIVATE')
(src/'Spine.cmake').write_text(spine,encoding='utf8')
copyfile('Engine.cmake',src/'CMakeLists.txt')
replace('pch.h','#if !defined (Q_OS_ANDROID)','#if !defined (Q_OS_ANDROID) && !defined(Q_OS_IOS)')
replace('core/util.cpp','ret = QSysInfo::machineUniqueId();','''QSettings preferences;
  ret=preferences.value("installId").toString();
  if(ret.isEmpty()){
    ret=QUuid::createUuid().toString(QUuid::WithoutBraces);
    preferences.setValue("installId",ret);
  }''')
p='ui/qmlbackend.cpp'
inject(p)
replace(p,'server->listen(QHostAddress::Any, port)','server->listen(QHostAddress::LocalHost, port)')
replace(p,'return touchAndRead("freekill.client.config.json", "{}");','return Mobile::load(touchAndRead("freekill.client.config.json", "{}"));')
replace(p,'''  QFile c("freekill.client.config.json");
  if (!c.open(QIODevice::WriteOnly)) return;
  c.write(conf.toUtf8());
  c.close();''','  Mobile::save(conf);')
p='client/client.cpp'
inject(p)
replace('client/client.h','  QString password;', '''  QString password;
  bool mobileOwner=false, mobileVerified=false, mobileSetup=false;''')
replace(p,'  start_connent_timestamp =','  mobileOwner=Mobile::matches(server,port);\n  start_connent_timestamp =')
replace(p,'  auto cipherText = pubEncrypt(pubkey.toUtf8(), password.toUtf8());','''  if (mobileVerified || !Mobile::credentials(screenName,password,pubkey,mobileOwner)) {
    emit error_message(tr("Check the server identity and re-enter the password."));
    return;
  }
  auto cipherText = pubEncrypt(pubkey.toUtf8(), password.toUtf8());
  if(cipherText.isEmpty()){ emit error_message(tr("Unable to prepare login.")); return; }
  mobileVerified = true;''')
replace(p,'  auto rand_generator =','  if(!p_ptr->rsa || RSA_size(p_ptr->rsa)<256 || data.size()>128)return {};\n  auto rand_generator =')
replace(p,'  RSA_public_encrypt(data.length() + 32,','  int written=RSA_public_encrypt(data.length() + 32,')
replace(p,'  return QByteArray { (const char *)buf, RSA_size(p_ptr->rsa) };','''  OPENSSL_cleanse(data_bytes.data(),size_t(data_bytes.size()));
  if(written!=RSA_size(p_ptr->rsa))return {};
  return QByteArray { (const char *)buf, written };''')
replace(p,'  L->call("ClientCallback",','''  if(mobileOwner && mobileVerified && command=="Setup") {
    const auto row=QCborValue::fromCbor(json_data).toArray();
    if(row.size()>=3) {
      const auto v=row.at(1);
      mobileSetup=(v.isByteArray()?QString::fromUtf8(v.toByteArray()):v.toString())==screenName;
    }
  }
  if(command=="EnterLobby" || command=="EnterRoom") {
    if(mobileOwner && mobileSetup && !password.isEmpty()) Mobile::accepted(screenName,password);
    password.clear(); mobileSetup=false;
  }
  L->call("ClientCallback",''')
p='core/packman.cpp'
inject(p)
replace(p,'#include <git2/errors.h>', '#include <git2/errors.h>\n#include <git2/sys/errors.h>')
replace(p,'  bool ret = is_head_newer_than_commit','  if (Mobile::bundled("freekill-core")) return true;\n  bool ret = is_head_newer_than_commit')
replace(p,'  auto f = [=, this] {','''  auto f = [=, this] {
    const auto incoming=QJsonDocument::fromJson(jsonData.toUtf8()).array();
    const QRegularExpression safeName("^[A-Za-z0-9_][A-Za-z0-9_.-]{0,87}$");
    const QRegularExpression safeUrl("^https://[a-zA-Z0-9.-]+/[a-zA-Z0-9_./-]+$");
    const QRegularExpression safeHash("^[a-f0-9]{40}$");
    for(const auto &e:incoming) {
      auto obj=e.toObject();auto n=obj["name"].toString();auto u=obj["url"].toString();
      if(!safeName.match(n).hasMatch() || !safeUrl.match(u).hasMatch() ||
          !safeHash.match(obj["hash"].toString()).hasMatch() || extract_pack_name(u)!=n) {
        Backend->notifyUI("PackageDownloadError",QStringLiteral("Invalid extension manifest"));return;
      }
      if(Mobile::bundled(n) && !Mobile::stage(n,u,obj["hash"].toString())) {
        Backend->notifyUI("PackageDownloadError",QStringLiteral("Package staging failed: ")+n);return;
      }
    }''')
replace(p,'    if (open(name, head_repo) == 0','    if (!Mobile::bundled(name) && open(name, head_repo) == 0')
replace(p,'int PackMan::upgradePack(const QString &pack) {','''int PackMan::upgradePack(const QString &pack) {
  if(Mobile::bundled(pack) && !Mobile::stage(pack,QString(),QString()))return -1;''')
replace(p,'void PackMan::removePack(const QString &pack) {','''void PackMan::removePack(const QString &pack) {
  if(pack=="freekill-core" || !QRegularExpression("^[a-zA-Z0-9_-][a-zA-Z0-9_.-]*$").match(pack).hasMatch())return;''')
replace(p,'  git_repository *raw = nullptr;\n  git_clone_options opt;', '''  if(!QRegularExpression("^[A-Za-z0-9_][A-Za-z0-9_.-]*$").match(fileName).hasMatch() ||
     !QRegularExpression("^https://[a-zA-Z0-9.-]+/[a-zA-Z0-9_./-]+$").match(u).hasMatch() ||
     QFileInfo::exists(clonePath)) {git_error_set_str(GIT_ERROR_INVALID,"Invalid or existing extension");return -1;}
  git_repository *raw = nullptr;
  git_clone_options opt;''')
f=src/p
f.write_text(f.read_text(encoding='utf8').replace('arg(error->message)','arg(error ? error->message : "Extension sync failed")'),encoding='utf8')
