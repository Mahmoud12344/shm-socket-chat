/****************************************************************************
** Meta object code from reading C++ file 'RoomSession.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.11.2)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../src/ui/RoomSession.h"
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>


#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'RoomSession.h' doesn't include <QObject>."
#elif Q_MOC_OUTPUT_REVISION != 69
#error "This file was generated using the moc from 6.11.2. It"
#error "cannot be used with the include files from this version of Qt."
#error "(The moc has changed too much.)"
#endif

#ifndef Q_CONSTINIT
#define Q_CONSTINIT
#endif

QT_WARNING_PUSH
QT_WARNING_DISABLE_DEPRECATED
QT_WARNING_DISABLE_GCC("-Wuseless-cast")
namespace {
struct qt_meta_tag_ZN11RoomSessionE_t {};
} // unnamed namespace

template <> constexpr inline auto RoomSession::qt_create_metaobjectdata<qt_meta_tag_ZN11RoomSessionE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData {
        "RoomSession",
        "inspected",
        "",
        "request",
        "RoomInfo",
        "info",
        "error",
        "opened",
        "id",
        "generation",
        "message",
        "ChatMessage",
        "roster",
        "users",
        "metrics",
        "Telemetry",
        "sent",
        "text",
        "connected",
        "connectionLost",
        "reason",
        "disconnected",
        "stopped"
    };

    QtMocHelpers::UintData qt_methods {
        // Signal 'inspected'
        QtMocHelpers::SignalData<void(quint64, const RoomInfo &, const QString &)>(1, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::ULongLong, 3 }, { 0x80000000 | 4, 5 }, { QMetaType::QString, 6 },
        }}),
        // Signal 'opened'
        QtMocHelpers::SignalData<void(quint64, quint64, const QString &)>(7, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::ULongLong, 8 }, { QMetaType::ULongLong, 9 }, { QMetaType::QString, 6 },
        }}),
        // Signal 'message'
        QtMocHelpers::SignalData<void(quint64, quint64, const ChatMessage &)>(10, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::ULongLong, 8 }, { QMetaType::ULongLong, 9 }, { 0x80000000 | 11, 10 },
        }}),
        // Signal 'roster'
        QtMocHelpers::SignalData<void(quint64, quint64, const QStringList &)>(12, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::ULongLong, 8 }, { QMetaType::ULongLong, 9 }, { QMetaType::QStringList, 13 },
        }}),
        // Signal 'metrics'
        QtMocHelpers::SignalData<void(quint64, quint64, const Telemetry &)>(14, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::ULongLong, 8 }, { QMetaType::ULongLong, 9 }, { 0x80000000 | 15, 14 },
        }}),
        // Signal 'sent'
        QtMocHelpers::SignalData<void(quint64, quint64, const QString &, const QString &, bool)>(16, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::ULongLong, 8 }, { QMetaType::ULongLong, 9 }, { QMetaType::QString, 17 }, { QMetaType::QString, 6 },
            { QMetaType::Bool, 18 },
        }}),
        // Signal 'connectionLost'
        QtMocHelpers::SignalData<void(quint64, quint64, const QString &)>(19, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::ULongLong, 8 }, { QMetaType::ULongLong, 9 }, { QMetaType::QString, 20 },
        }}),
        // Signal 'disconnected'
        QtMocHelpers::SignalData<void(quint64, quint64)>(21, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::ULongLong, 8 }, { QMetaType::ULongLong, 9 },
        }}),
        // Signal 'stopped'
        QtMocHelpers::SignalData<void()>(22, 2, QMC::AccessPublic, QMetaType::Void),
    };
    QtMocHelpers::UintData qt_properties {
    };
    QtMocHelpers::UintData qt_enums {
    };
    return QtMocHelpers::metaObjectData<RoomSession, qt_meta_tag_ZN11RoomSessionE_t>(QMC::MetaObjectFlag{}, qt_stringData,
            qt_methods, qt_properties, qt_enums);
}
Q_CONSTINIT const QMetaObject RoomSession::staticMetaObject = { {
    QMetaObject::SuperData::link<QObject::staticMetaObject>(),
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN11RoomSessionE_t>.stringdata,
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN11RoomSessionE_t>.data,
    qt_static_metacall,
    nullptr,
    qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN11RoomSessionE_t>.metaTypes,
    nullptr
} };

void RoomSession::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<RoomSession *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0: _t->inspected((*reinterpret_cast<std::add_pointer_t<quint64>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<RoomInfo>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[3]))); break;
        case 1: _t->opened((*reinterpret_cast<std::add_pointer_t<quint64>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<quint64>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[3]))); break;
        case 2: _t->message((*reinterpret_cast<std::add_pointer_t<quint64>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<quint64>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<ChatMessage>>(_a[3]))); break;
        case 3: _t->roster((*reinterpret_cast<std::add_pointer_t<quint64>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<quint64>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QStringList>>(_a[3]))); break;
        case 4: _t->metrics((*reinterpret_cast<std::add_pointer_t<quint64>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<quint64>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<Telemetry>>(_a[3]))); break;
        case 5: _t->sent((*reinterpret_cast<std::add_pointer_t<quint64>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<quint64>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[3])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[4])),(*reinterpret_cast<std::add_pointer_t<bool>>(_a[5]))); break;
        case 6: _t->connectionLost((*reinterpret_cast<std::add_pointer_t<quint64>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<quint64>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[3]))); break;
        case 7: _t->disconnected((*reinterpret_cast<std::add_pointer_t<quint64>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<quint64>>(_a[2]))); break;
        case 8: _t->stopped(); break;
        default: ;
        }
    }
    if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        switch (_id) {
        default: *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType(); break;
        case 0:
            switch (*reinterpret_cast<int*>(_a[1])) {
            default: *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType(); break;
            case 1:
                *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType::fromType< RoomInfo >(); break;
            }
            break;
        case 2:
            switch (*reinterpret_cast<int*>(_a[1])) {
            default: *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType(); break;
            case 2:
                *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType::fromType< ChatMessage >(); break;
            }
            break;
        case 4:
            switch (*reinterpret_cast<int*>(_a[1])) {
            default: *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType(); break;
            case 2:
                *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType::fromType< Telemetry >(); break;
            }
            break;
        }
    }
    if (_c == QMetaObject::IndexOfMethod) {
        if (QtMocHelpers::indexOfMethod<void (RoomSession::*)(quint64 , const RoomInfo & , const QString & )>(_a, &RoomSession::inspected, 0))
            return;
        if (QtMocHelpers::indexOfMethod<void (RoomSession::*)(quint64 , quint64 , const QString & )>(_a, &RoomSession::opened, 1))
            return;
        if (QtMocHelpers::indexOfMethod<void (RoomSession::*)(quint64 , quint64 , const ChatMessage & )>(_a, &RoomSession::message, 2))
            return;
        if (QtMocHelpers::indexOfMethod<void (RoomSession::*)(quint64 , quint64 , const QStringList & )>(_a, &RoomSession::roster, 3))
            return;
        if (QtMocHelpers::indexOfMethod<void (RoomSession::*)(quint64 , quint64 , const Telemetry & )>(_a, &RoomSession::metrics, 4))
            return;
        if (QtMocHelpers::indexOfMethod<void (RoomSession::*)(quint64 , quint64 , const QString & , const QString & , bool )>(_a, &RoomSession::sent, 5))
            return;
        if (QtMocHelpers::indexOfMethod<void (RoomSession::*)(quint64 , quint64 , const QString & )>(_a, &RoomSession::connectionLost, 6))
            return;
        if (QtMocHelpers::indexOfMethod<void (RoomSession::*)(quint64 , quint64 )>(_a, &RoomSession::disconnected, 7))
            return;
        if (QtMocHelpers::indexOfMethod<void (RoomSession::*)()>(_a, &RoomSession::stopped, 8))
            return;
    }
}

const QMetaObject *RoomSession::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *RoomSession::qt_metacast(const char *_clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN11RoomSessionE_t>.strings))
        return static_cast<void*>(this);
    return QObject::qt_metacast(_clname);
}

int RoomSession::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QObject::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 9)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 9;
    }
    if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 9)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 9;
    }
    return _id;
}

// SIGNAL 0
void RoomSession::inspected(quint64 _t1, const RoomInfo & _t2, const QString & _t3)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 0, nullptr, _t1, _t2, _t3);
}

// SIGNAL 1
void RoomSession::opened(quint64 _t1, quint64 _t2, const QString & _t3)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 1, nullptr, _t1, _t2, _t3);
}

// SIGNAL 2
void RoomSession::message(quint64 _t1, quint64 _t2, const ChatMessage & _t3)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 2, nullptr, _t1, _t2, _t3);
}

// SIGNAL 3
void RoomSession::roster(quint64 _t1, quint64 _t2, const QStringList & _t3)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 3, nullptr, _t1, _t2, _t3);
}

// SIGNAL 4
void RoomSession::metrics(quint64 _t1, quint64 _t2, const Telemetry & _t3)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 4, nullptr, _t1, _t2, _t3);
}

// SIGNAL 5
void RoomSession::sent(quint64 _t1, quint64 _t2, const QString & _t3, const QString & _t4, bool _t5)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 5, nullptr, _t1, _t2, _t3, _t4, _t5);
}

// SIGNAL 6
void RoomSession::connectionLost(quint64 _t1, quint64 _t2, const QString & _t3)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 6, nullptr, _t1, _t2, _t3);
}

// SIGNAL 7
void RoomSession::disconnected(quint64 _t1, quint64 _t2)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 7, nullptr, _t1, _t2);
}

// SIGNAL 8
void RoomSession::stopped()
{
    QMetaObject::activate(this, &staticMetaObject, 8, nullptr);
}
QT_WARNING_POP
