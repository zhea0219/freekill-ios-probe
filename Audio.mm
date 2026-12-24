// SPDX-License-Identifier: GPL-3.0-or-later
#import <AVFoundation/AVFoundation.h>
#include "ui/soloudplayer.h"
#include <QDir>
#include <QFileInfo>
#include <QCoreApplication>
#include <QMetaObject>
namespace SoloudPlayer {
static NSMutableArray<AVAudioPlayer *> *players;
bool init() {return true;}
void playFile(const QString &path,float volume) {
    QMetaObject::invokeMethod(qApp, [path,volume]{
        @autoreleasepool {
            if(!players) players=[NSMutableArray array];
            for(AVAudioPlayer *p in [players copy]) if(!p.playing) [players removeObject:p];
            if(players.count>=12)return;
            NSString *local=QFileInfo(path).absoluteFilePath().toNSString();
            AVAudioPlayer *p=[[AVAudioPlayer alloc] initWithContentsOfURL:[NSURL fileURLWithPath:local] error:nil];
            if(!p)return;
            p.volume=volume;
            if([p play]) [players addObject:p];
        }
    },Qt::QueuedConnection);
}
void stopAll(){ for(AVAudioPlayer *p in players) [p stop]; [players removeAllObjects]; }
void setVolume(float v){ for(AVAudioPlayer *p in players)p.volume=v; }
void shutdown(){stopAll();}
}
