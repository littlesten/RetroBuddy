// intaketest <base folder> [keep]: adds everything in <base>/downloads, as the app would, and says what happened
#include "../src/intake.h"
#include <iostream>
int main(int c, char** v) { Intake k; std::vector<Arrival> a; std::error_code e; std::vector<fs::path> f; for (auto& q : fs::directory_iterator(fs::path(v[1]) / "downloads")) f.push_back(q.path()); std::sort(f.begin(), f.end());
  for (auto& p : f) if (fs::is_regular_file(p) && !laterPart(p)) { Arrival x; x.arc = isArchive(p); x.files = x.arc ? archiveParts(p) : std::vector<fs::path>{p}; if (extOf(p) == ".bin") continue; a.push_back(x); } k.start(a, v[1], c < 3); while (!k.over) std::this_thread::sleep_for(std::chrono::milliseconds(5)); Outcome o; while (k.take(o)) std::cout << (o.bad ? "BAD " : "ok  ") << o.name << "  games " << o.ok << " bios " << o.bios << " dup " << o.dup << (o.why.empty() ? "" : "  why: " + o.why) << "\n"; }
