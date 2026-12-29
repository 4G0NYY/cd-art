#include "windowsrecorder.h"
#include <QDir>
#include <QScopeGuard>
#include <comdef.h>
#include <shlwapi.h>
#include <windows.h>

namespace {
void check(HRESULT hr, const wchar_t *operation) {
    if (FAILED(hr))
        throw QString("%1 failed (0x%2)")
            .arg(QString::fromWCharArray(operation))
            .arg(quint32(hr), 8, 16, QChar('0'));
}

// MinGW lacks imapi2.h. IMAPI2 exposes the same recorder objects through Automation.
_variant_t create(const wchar_t *name) {
    CLSID clsid;
    check(CLSIDFromProgID(name, &clsid), name);
    IDispatch *object = nullptr;
    check(CoCreateInstance(clsid, nullptr, CLSCTX_INPROC_SERVER, IID_IDispatch,
                           reinterpret_cast<void **>(&object)),
          name);
    return _variant_t(object, false);
}

_variant_t invoke(const _variant_t &object, const wchar_t *name, WORD flags,
                  std::initializer_list<_variant_t> arguments = {}) {
    auto idName = const_cast<wchar_t *>(name);
    DISPID id;
    check(object.pdispVal->GetIDsOfNames(IID_NULL, &idName, 1, LOCALE_USER_DEFAULT, &id), name);
    DISPID put = DISPID_PROPERTYPUT;
    DISPPARAMS params{};
    if (flags == DISPATCH_PROPERTYPUT) {
        params.cNamedArgs = 1;
        params.rgdispidNamedArgs = &put;
    }
    // IDispatch takes positional arguments in reverse order.
    VARIANT values[2]{};
    if (arguments.size() > 2)
        throw QStringLiteral("Too many IMAPI arguments");
    params.cArgs = UINT(arguments.size());
    params.rgvarg = values;
    int i = params.cArgs;
    for (const auto &arg : arguments)
        values[--i] = static_cast<const VARIANT &>(arg);
    _variant_t result;
    EXCEPINFO error{};
    HRESULT hr = object.pdispVal->Invoke(id, IID_NULL, LOCALE_USER_DEFAULT, flags, &params, &result,
                                         &error, nullptr);
    SysFreeString(error.bstrDescription);
    SysFreeString(error.bstrSource);
    SysFreeString(error.bstrHelpFile);
    check(hr == DISP_E_EXCEPTION && FAILED(error.scode) ? error.scode : hr, name);
    return result;
}

_variant_t findRecorder(QString drive) {
    auto master = create(L"IMAPI2.MsftDiscMaster2");
    int count = int(invoke(master, L"Count", DISPATCH_PROPERTYGET));
    for (int i = 0; i < count; ++i) {
        auto recorder = create(L"IMAPI2.MsftDiscRecorder2");
        auto id = invoke(master, L"Item", DISPATCH_PROPERTYGET, {i});
        invoke(recorder, L"InitializeDiscRecorder", DISPATCH_METHOD, {id});
        auto paths = invoke(recorder, L"VolumePathNames", DISPATCH_PROPERTYGET);
        if (paths.vt != (VT_ARRAY | VT_VARIANT))
            continue;
        LONG first, last;
        check(SafeArrayGetLBound(paths.parray, 1, &first), L"Volume paths");
        check(SafeArrayGetUBound(paths.parray, 1, &last), L"Volume paths");
        for (LONG j = first; j <= last; ++j) {
            _variant_t path;
            check(SafeArrayGetElement(paths.parray, &j, &path), L"Volume path");
            if (path.vt == VT_BSTR &&
                QString::fromWCharArray(path.bstrVal).toUpper() == drive.toUpper() + "\\")
                return recorder;
        }
    }
    throw QStringLiteral("IMAPI2 could not find the selected recorder.");
}

_variant_t formatFor(const _variant_t &recorder, bool data) {
    auto format = create(data ? L"IMAPI2.MsftDiscFormat2Data" : L"IMAPI2.MsftDiscFormat2TrackAtOnce");
    invoke(format, L"ClientName", DISPATCH_PROPERTYPUT, {L"CD Art"});
    invoke(format, L"Recorder", DISPATCH_PROPERTYPUT, {recorder});
    if (!bool(invoke(format, L"IsCurrentMediaSupported", DISPATCH_METHOD, {recorder})))
        throw QStringLiteral("The drive does not support this recording mode with this disc.");
    return format;
}

WindowsDisc blankDisc(const _variant_t &format) {
    int type = int(invoke(format, L"CurrentPhysicalMediaType", DISPATCH_PROPERTYGET));
    if (type != 2 && type != 3)
        return {0, "Insert a CD-R or CD-RW."};
    QString medium = type == 2 ? "CD-R" : "CD-RW";
    if (!bool(invoke(format, L"MediaPhysicallyBlank", DISPATCH_PROPERTYGET)))
        return {0, medium + " is not blank."};
    int capacity = int(invoke(format, L"FreeSectorsOnMedia", DISPATCH_PROPERTYGET));
    return {capacity, QString("%1 • %2 writable sectors").arg(medium).arg(capacity)};
}

WindowsDisc operate(QString drive, QString path, int sectors, int speed, bool data) {
    try {
        check(CoInitializeEx(nullptr, COINIT_MULTITHREADED), L"COM initialization");
        auto cleanup = qScopeGuard([] { CoUninitialize(); });
        auto recorder = findRecorder(drive);
        auto info = blankDisc(formatFor(recorder, true));
        if (path.isEmpty())
            return info;
        if (info.capacity < sectors)
            throw QStringLiteral("Blank CD required with enough free space.");
        IStream *stream = nullptr;
        check(SHCreateStreamOnFileEx(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(path).utf16()),
                                     STGM_READ | STGM_SHARE_DENY_WRITE, FILE_ATTRIBUTE_NORMAL, FALSE,
                                     nullptr, &stream),
              L"Open image");
        _variant_t source(static_cast<IUnknown *>(stream), false);
        STATSTG stat{};
        check(stream->Stat(&stat, STATFLAG_NONAME), L"Image size");
        if (sectors <= 0 || stat.cbSize.QuadPart != quint64(sectors) * (data ? 2048 : 2352))
            throw QStringLiteral("Unexpected disc image length.");
        auto format = formatFor(recorder, data);
        if (data) {
            invoke(format, L"ForceMediaToBeClosed", DISPATCH_PROPERTYPUT, {true});
            invoke(format, L"SetWriteSpeed", DISPATCH_METHOD, {speed * 75, false});
            invoke(format, L"Write", DISPATCH_METHOD, {source});
        } else {
            invoke(format, L"DoNotFinalizeMedia", DISPATCH_PROPERTYPUT, {false});
            invoke(format, L"PrepareMedia", DISPATCH_METHOD);
            try {
                if (int(invoke(format, L"FreeSectorsOnMedia", DISPATCH_PROPERTYGET)) < sectors)
                    throw QStringLiteral("The audio session will not fit.");
                invoke(format, L"SetWriteSpeed", DISPATCH_METHOD, {speed * 75, false});
                invoke(format, L"AddAudioTrack", DISPATCH_METHOD, {source});
            } catch (...) {
                try {
                    invoke(format, L"ReleaseMedia", DISPATCH_METHOD);
                } catch (...) {
                }
                throw;
            }
            invoke(format, L"ReleaseMedia", DISPATCH_METHOD);
        }
        return {};
    } catch (const QString &message) {
        return {0, message};
    } catch (const _com_error &error) {
        return {0, QString("IMAPI2 error 0x%1").arg(quint32(error.Error()), 8, 16, QChar('0'))};
    }
}
}

WindowsDisc inspectWindowsDisc(QString drive) { return operate(drive, {}, 0, 0, true); }
QString writeWindowsDisc(QString drive, QString path, int sectors, int speed, bool data) {
    return operate(drive, path, sectors, speed, data).message;
}
