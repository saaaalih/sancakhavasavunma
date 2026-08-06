#include "sancak/serial_transport.hpp"

#ifdef __linux__
#include <fcntl.h>
#include <termios.h>
#include <unistd.h>

#include <cerrno>
#endif

namespace sancak {

#ifdef __linux__

namespace {

class LinuxSerialPort final : public ITransport {
public:
    LinuxSerialPort(const std::string& port, int baud_rate) {
        fd_ = ::open(port.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
        if (fd_ < 0) return;

        termios tty{};
        if (tcgetattr(fd_, &tty) != 0) {
            closeFd();
            return;
        }
        speed_t baud = B115200;
        switch (baud_rate) {
            case 9600: baud = B9600; break;
            case 19200: baud = B19200; break;
            case 38400: baud = B38400; break;
            case 57600: baud = B57600; break;
            case 115200: baud = B115200; break;
            default: baud = B115200; break;
        }
        cfsetospeed(&tty, baud);
        cfsetispeed(&tty, baud);
        // Raw 8N1, akış kontrolü yok (ARDUINO_GELISTIRICI_NOTLARI ile uyumlu)
        tty.c_cflag = (tty.c_cflag & ~CSIZE) | CS8;
        tty.c_cflag |= CLOCAL | CREAD;
        tty.c_cflag &= ~(PARENB | PARODD | CSTOPB | CRTSCTS);
        tty.c_iflag = 0;
        tty.c_oflag = 0;
        tty.c_lflag = 0;
        tty.c_cc[VMIN] = 0;
        tty.c_cc[VTIME] = 0;
        tcflush(fd_, TCIFLUSH);
        if (tcsetattr(fd_, TCSANOW, &tty) != 0) {
            closeFd();
        }
    }

    ~LinuxSerialPort() override { closeFd(); }

    bool isOpen() const override { return fd_ >= 0; }

    size_t read(uint8_t* buf, size_t max_len) override {
        if (fd_ < 0) return 0;
        const ssize_t n = ::read(fd_, buf, max_len);
        return n > 0 ? static_cast<size_t>(n) : 0;
    }

    bool write(const uint8_t* data, size_t len) override {
        if (fd_ < 0) return false;
        size_t written = 0;
        while (written < len) {
            const ssize_t n = ::write(fd_, data + written, len - written);
            if (n > 0) {
                written += static_cast<size_t>(n);
            } else if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
                continue;  // kısa süreli dolu tampon; tekrar dene
            } else {
                return false;
            }
        }
        return true;
    }

private:
    void closeFd() {
        if (fd_ >= 0) {
            ::close(fd_);
            fd_ = -1;
        }
    }

    int fd_ = -1;
};

}  // namespace

std::unique_ptr<ITransport> openSerialPort(const std::string& port, int baud_rate) {
    auto p = std::make_unique<LinuxSerialPort>(port, baud_rate);
    if (!p->isOpen()) return nullptr;
    return p;
}

#else

std::unique_ptr<ITransport> openSerialPort(const std::string& port, int baud_rate) {
    (void)port;
    (void)baud_rate;
    return nullptr;  // hedef donanım Linux (RPi); Windows'ta testler FakeTransport kullanır
}

#endif

}  // namespace sancak
