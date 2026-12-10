#pragma once
#include <QByteArray>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSslCertificate>
#include <QSslConfiguration>
#include <QString>
#include <QUrl>
#include <QUrlQuery>

// Downloadportal des LVermGeo Schleswig-Holstein: 1-km-Kacheln, ETRS89/UTM32, Kachelname "<x>_<y>" in km.
// Die Download-Links stehen in den GeoJSON-Indizes des Massendownloads.
namespace OpenDataSH {

inline const QString kPortal = QStringLiteral("https://geodaten.schleswig-holstein.de/gaialight-sh/_apps/dladownload/");
inline const QString kDgmIndexUrl = kPortal + QStringLiteral("single.php?file=DGM1_SH__Massendownload.geojson&id=4");
inline const QString kLod2IndexUrl = kPortal + QStringLiteral("single.php?file=LOD2_SH_Massendownload.geojson&id=4");

// Der Server liefert sein Zwischenzertifikat nicht mit aus. Dieses öffentliche Zertifikat
// (D-TRUST BR CA 1-20-1 2020, ausgestellt von D-TRUST BR Root CA 1 2020, gültig bis 11.02.2035,
// SHA-256 19:9A:B2:AA:AF:FF:40:40:1E:0A:3B:7B:87:EE:99:64:65:9E:FF:A9:4A:1F:EC:BE:91:8A:E1:36:E4:B4:E0:A8,
// Quelle http://www.d-trust.net/cgi-bin/D-TRUST_BR_CA_1-20-1_2020.crt) ergänzt die Kette.
// Die Prüfung endet weiterhin an der Wurzel im Zertifikatsspeicher des Systems.
inline const QByteArray kIntermediatePem = R"(-----BEGIN CERTIFICATE-----
MIIEoDCCBCagAwIBAgIQU93idhGfHPteLRLG4TuosTAKBggqhkjOPQQDAzBIMQsw
CQYDVQQGEwJERTEVMBMGA1UEChMMRC1UcnVzdCBHbWJIMSIwIAYDVQQDExlELVRS
VVNUIEJSIFJvb3QgQ0EgMSAyMDIwMB4XDTIwMTEyNDEwMDIyNFoXDTM1MDIxMTA5
NDQ1OVowSDELMAkGA1UEBhMCREUxFTATBgNVBAoTDEQtVHJ1c3QgR21iSDEiMCAG
A1UEAxMZRC1UUlVTVCBCUiBDQSAxLTIwLTEgMjAyMDB2MBAGByqGSM49AgEGBSuB
BAAiA2IABEk73WnLtQN5kIYP0n9iV7XSi1lxst6xTmdzz8dZw0nKTiNwWSuhyARX
AKRlEkJLXVOS8RMZs8JWOYQJ/eLCsYmpMUgE7Viq8Eqwkkgge4/u/k/0u082ENb+
Ed3AZsstqKOCAtMwggLPMB0GA1UdJQQWMBQGCCsGAQUFBwMBBggrBgEFBQcDAjAf
BgNVHSMEGDAWgBRzkRCr/1WzWnwJJdWyugiga6sfbTCCAQsGCCsGAQUFBwEBBIH+
MIH7MDQGCCsGAQUFBzABhihodHRwOi8vYnItcm9vdC1jYTEtMjAyMC5vY3NwLmQt
dHJ1c3QubmV0MEgGCCsGAQUFBzAChjxodHRwOi8vd3d3LmQtdHJ1c3QubmV0L2Nn
aS1iaW4vRC1UUlVTVF9CUl9Sb290X0NBXzFfMjAyMC5jcnQweQYIKwYBBQUHMAKG
bWxkYXA6Ly9kaXJlY3RvcnkuZC10cnVzdC5uZXQvQ049RC1UUlVTVCUyMEJSJTIw
Um9vdCUyMENBJTIwMSUyMDIwMjAsTz1ELVRydXN0JTIwR21iSCxDPURFP2NBQ2Vy
dGlmaWNhdGU/YmFzZT8wcgYDVR0gBGswaTBTBgsrBgEEAaU0AoFKAjBEMEIGCCsG
AQUFBwIBFjZodHRwOi8vd3d3LmQtdHJ1c3QubmV0L2ludGVybmV0L2ZpbGVzL0Qt
VFJVU1RfVFNQUy5wZGYwCAYGBACPegEHMAgGBmeBDAECAjCBxgYDVR0fBIG+MIG7
MD6gPKA6hjhodHRwOi8vY3JsLmQtdHJ1c3QubmV0L2NybC9kLXRydXN0X2JyX3Jv
b3RfY2FfMV8yMDIwLmNybDB5oHegdYZzbGRhcDovL2RpcmVjdG9yeS5kLXRydXN0
Lm5ldC9DTj1ELVRSVVNUJTIwQlIlMjBSb290JTIwQ0ElMjAxJTIwMjAyMCxPPUQt
VHJ1c3QlMjBHbWJILEM9REU/Y2VydGlmaWNhdGVyZXZvY2F0aW9ubGlzdDAdBgNV
HQ4EFgQU/puF5fg8ScRu9ZonRIpFZb31H4owDgYDVR0PAQH/BAQDAgEGMBIGA1Ud
EwEB/wQIMAYBAf8CAQAwCgYIKoZIzj0EAwMDaAAwZQIwIVTQF/RpBshAG5977HCU
wvtju+Lj1ZKIF2K8HcqmTlVw5NJM4PD7tvYc1QeW7q4pAjEAiC+ob5aqEbpbxZXr
CrhIztRQ5KVV+XOmXo4aiAxXL4moY1i/GZMjjfWjjXHEgpHX
-----END CERTIFICATE-----
)";

// Systemzertifikate plus das fehlende Zwischenzertifikat.
inline QSslConfiguration sslConfiguration()
{
    QSslConfiguration config = QSslConfiguration::defaultConfiguration();
    // Unter Linux lädt Qt die Systemzertifikate erst bei Bedarf; caCertificates() ist dann leer.
    // Eine eigene Liste schaltet dieses Nachladen ab, deshalb kommen die Systemzertifikate ausdrücklich dazu.
    QList<QSslCertificate> cas = QSslConfiguration::systemCaCertificates();
    cas += QSslCertificate::fromData(kIntermediatePem, QSsl::Pem);
    config.setCaCertificates(cas);
    return config;
}

// Kachelname -> Download-Link aus einem Massendownload-GeoJSON. Der Kachelname steht im Parameter "file"
// des Links (dgm1_32_<x>_<y>_1_sh_<jahr>.xyz bzw. LoD2_32_<x>_<y>_1_SH.xml).
inline QHash<QString, QString> parseIndex(const QByteArray& geojson)
{
    static const QRegularExpression re(QStringLiteral(R"(^(?:dgm1|LoD2)_32_(\d+_\d+)_1_(?:sh|SH)(?:_\d{4})?\.(?:xyz|xml)$)"));
    QHash<QString, QString> links;
    const QJsonArray features = QJsonDocument::fromJson(geojson).object().value("features").toArray();
    for (const QJsonValue& value : features) {
        const QJsonObject props = value.toObject().value("properties").toObject();
        const QString link = props.contains("link_data") ? props.value("link_data").toString()
                                                         : props.value("data_link").toString();
        const QString file = QUrlQuery(QUrl(link)).queryItemValue("file");
        const auto match = re.match(file);
        if (match.hasMatch()) {
            links.insert(match.captured(1), link);
        }
    }
    return links;
}

} // namespace OpenDataSH
