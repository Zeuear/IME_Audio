#include <gtest/gtest.h>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include "snippets/SnippetStore.h"

namespace {
QByteArray readAll(const QString& path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}
}

TEST(SnippetStoreCorrupt, DamagedFileIsBackedUpBeforeAnythingOverwritesIt) {
    QTemporaryDir dir;
    QDir().mkpath(dir.filePath("data"));
    const QString path = dir.filePath("data/snippets.json");
    const QByteArray damaged = "{ \"trees\": [ broken";
    QFile f(path);
    ASSERT_TRUE(f.open(QIODevice::WriteOnly));
    f.write(damaged);
    f.close();

    SnippetStore store(path);
    EXPECT_FALSE(store.load());
    ASSERT_FALSE(store.backupPath().isEmpty());
    store.save();
    store.flush();
    EXPECT_EQ(readAll(store.backupPath()), damaged);
    EXPECT_NE(readAll(path), damaged);

    SnippetStore again(path);
    EXPECT_TRUE(again.load());
    EXPECT_TRUE(again.backupPath().isEmpty());
}
