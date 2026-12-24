#include <QCoreApplication>
#include <QPointer>
#include <QSemaphore>
#include "core/job.h"

class TestJob final : public Fm::Job {
public:
    void exec() override {
        ready.acquire();
    }
    QSemaphore ready;
};

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QSemaphore emitting, resume;
    QThread* worker = nullptr;
    QPointer<TestJob> job = new TestJob;
    job->setAutoDelete(true);
    job->runAsync();

    // Hold the last callback open while the owner processes pending deletions.
    QObject::connect(job, &Fm::Job::finished, &app, [&]() {
        worker = QThread::currentThread();
        emitting.release();
        resume.acquire();
    }, Qt::DirectConnection);
    job->ready.release();
    emitting.acquire();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    const bool deletedDuringSignal = job.isNull();
    resume.release();
    worker->wait();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    if(deletedDuringSignal || job) {
        qWarning("%s", deletedDuringSignal ? "Job deleted during finished()" : "Job not deleted after worker exit");
        return 1;
    }
    return 0;
}
