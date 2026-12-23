#include <iostream>
#include <string>
#include <sys/socket.h>
#include <unistd.h>

#include "studio.h"

namespace {

int failures = 0;

std::string ask(const std::string &verb, std::string arg, int expected_status) {
  int fds[2];
  if (socketpair(AF_UNIX, SOCK_STREAM, 0, fds) != 0) {
    ++failures;
    return {};
  }
  int status = handle_studio_request(verb.c_str(), &arg[0], fds[0]);
  shutdown(fds[0], SHUT_WR);
  std::string reply;
  char chunk[256];
  for (ssize_t n = 0; (n = recv(fds[1], chunk, sizeof(chunk), 0)) > 0;) {
    reply.append(chunk, (size_t)n);
  }
  close(fds[0]);
  close(fds[1]);
  if (status != expected_status) {
    std::cerr << verb << ": status " << status << "\n";
    ++failures;
  }
  return reply;
}

void expect(const std::string &verb, const std::string &arg, const std::string &expected) {
  std::string reply = ask(verb, arg, 200);
  if (reply != expected + "\n") {
    std::cerr << verb << " " << arg << ": " << reply;
    ++failures;
  }
}

}  // namespace

int main() {
  expect("CAPTION", "12:Studio camera ready\r\n", "rows=2 min=3334\nStudio\ncamera ready");
  expect("CAPTION", "12b:On air", "rows=1 min=1389\nOn air");
  expect("LAYERS", "push:50;push:50;hide:0", "layers=2 cover=50 refused=0");
  expect("LAYERS", "push:80;fade:50;pop;pop", "layers=0 cover=0 refused=1");
  expect("CUE", "24,100,2@1000", "frame=24 sub=0");
  expect("CUE", "30,200,1+500@1000", "frame=30 sub=0");
  expect("MARK", "13+20", "first=8 last=40");
  expect("TRACK", "open;key:10;key:20;trim:15;close", "saved=1 open=no refused=0");
  expect("LEVEL", "0", "bar=0");
  expect("LEVEL", "500/60", "bar=175");
  expect("WINDOW", "size:2;s:10;s:20;s:30", "count=2 mean=25 refused=0");
  expect("NOTICES", "add:one;add:two;next", "queued=1 bytes=3 refused=0\none");
  expect("PACK", "aaaaaaaabcd", "in=11 out=6 crc=3260611951");
  expect("STAGE", "open:8;put:abcd;back:1;put:xy;seal", "room=0 refused=0\nabcxy");
  expect("LEASES", "open:30;open:60;close:1", "live=1 current=2 refused=0");
  ask("CAPTION", "4:narrow", 400);
  ask("CUE", "0,100,1@5", 400);
  ask("UNKNOWN", "x", 400);
  return failures == 0 ? 0 : 1;
}
