#pragma once

#include <QColor>
#include <QPointF>
#include <QString>
#include <QVector>

// 1 天体。位置・速度は無次元単位（G = 1）で扱う。
struct Body
{
    QPointF pos;
    QPointF vel;
    double mass = 1.0;
    QColor color = Qt::white;
    QString name;
    QVector<QPointF> trail; // 描画用の軌跡（古い順）
};
