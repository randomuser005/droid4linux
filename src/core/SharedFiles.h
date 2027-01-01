#pragma once
#include <QStringList>
#include <QVariantList>

// Resolve guest document IDs relative to read-only directory handles.
// A stable root token prevents an old URI from pointing into a different share.
class SharedFiles
{
  public:
    explicit SharedFiles(const QVariantList &folders);
    ~SharedFiles();
    Q_DISABLE_COPY_MOVE(SharedFiles)
    QByteArray reply(const QByteArray &line) const;

  private:
    struct Root {
        int fd;
        QByteArray token;
        QString name;
        bool writable;
    };
    QList<Root> roots;
};
