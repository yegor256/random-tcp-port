//
// Copyright 2026 Yegor Bugayenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
// http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//

#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>

static bool trace = false;
static int selected = 0;
static int seen[100] = {};
static int fallback = 0;
static int actual = 0;

// Fixed start, so duplicate probing is reproducible.
static int fixed_rand() {
    return 0;
}

static int traced_bind(int sock, const struct sockaddr* address, socklen_t len) {
    const struct sockaddr_in* addr = (const struct sockaddr_in*) address;
    int port = ntohs(addr->sin_port);
    if (trace && port >= 5000 && port < 5100) {
        ++seen[port - 5000];
        if (port == selected) {
            return 0;
        }
        errno = EADDRINUSE;
        return -1;
    }
    if (trace) {
        assert(selected == 0);
        assert(addr->sin_family == AF_INET && port == 0);
        assert(addr->sin_addr.s_addr == htonl(INADDR_ANY));
        if (++fallback == 1) {
            errno = EADDRINUSE;
            return -1;
        }
    }
    return bind(sock, address, len);
}

static int traced_name(int sock, struct sockaddr* address, socklen_t* len) {
    int result = getsockname(sock, address, len);
    if (trace && result == 0) {
        actual = ntohs(((struct sockaddr_in*) address)->sin_port);
    }
    return result;
}

#define rand fixed_rand
#define bind traced_bind
#define getsockname traced_name
#define main reserve_cli
#include "reserve.cpp"
#undef main
#undef getsockname
#undef bind
#undef rand

static void limit_descriptors() {
    struct rlimit limit;
    assert(getrlimit(RLIMIT_NOFILE, &limit) == 0);
    limit.rlim_cur = limit.rlim_cur > 64 ? 64 : limit.rlim_cur;
    assert(setrlimit(RLIMIT_NOFILE, &limit) == 0);
}

int main(int argc, char** argv) {
    assert(argc == 2);
    if (strcmp(argv[1], "available") == 0) {
        limit_descriptors();
        for (int idx = 0; idx < 128; ++idx) {
            assert(available(0));
        }
    } else if (strcmp(argv[1], "occupied") == 0) {
        limit_descriptors();
        int sock = allocate();
        assert(sock >= 0);
        struct sockaddr_in addr = {};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        assert(bind(sock, (struct sockaddr*) &addr, sizeof(addr)) == 0);
        assert(listen(sock, 1) == 0);
        socklen_t len = sizeof(addr);
        assert(getsockname(sock, (struct sockaddr*) &addr, &len) == 0);
        for (int idx = 0; idx < 128; ++idx) {
            assert(!available(ntohs(addr.sin_port)));
        }
        assert(available(0));
        close(sock);
    } else if (strcmp(argv[1], "exhausted") == 0) {
        limit_descriptors();
        int descriptors[64];
        int count = 0;
        int fd;
        while ((fd = open("/dev/null", O_RDONLY)) >= 0) {
            assert(count < 64);
            descriptors[count++] = fd;
        }
        assert(errno == EMFILE);
        assert(allocate() < 0);
        assert(!available(0));
        for (int idx = 0; idx < count; ++idx) {
            assert(fcntl(descriptors[idx], F_GETFD) >= 0);
            close(descriptors[idx]);
        }
    } else if (strcmp(argv[1], "zero") == 0) {
        close(STDIN_FILENO);
        assert(available(0));
        assert(fcntl(STDIN_FILENO, F_GETFD) == -1 && errno == EBADF);
    } else {
        trace = true;
        selected = strcmp(argv[1], "traversal") == 0 ? 5099 : 0;
        assert(selected != 0 || strcmp(argv[1], "fallback") == 0);
        FILE* output = tmpfile();
        assert(output != NULL);
        assert(dup2(fileno(output), STDOUT_FILENO) == STDOUT_FILENO);
        assert(reserve_cli() == 0);
        fflush(stdout);
        rewind(output);
        int printed = 0;
        assert(fscanf(output, "%d", &printed) == 1);
        fclose(output);
        for (int idx = 0; idx < 100; ++idx) {
            assert(seen[idx] == 1);
        }
        if (selected != 0) {
            assert(fallback == 0 && printed == selected);
        } else {
            assert(fallback == 2 && actual >= 1024 && printed == actual);
        }
    }
    return 0;
}
