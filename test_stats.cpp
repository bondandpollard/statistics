// Regression tests for stats.cpp 1.03. Compile this file on its own.
// Run in a disposable working directory; test files are created here.
#define main stats_application_main
#include "stats.cpp"
#undef main
#include <cstdio>

int passed = 0, failed = 0;
void check(bool ok, const std::string& name) {
  std::cout << (ok ? "PASS: " : "FAIL: ") << name << '\n';
  if (ok) ++passed; else ++failed;
}
void write_fixture(const std::string& path, const std::string& contents) {
  std::ofstream out(path, std::ios::binary);
  out << contents;
  if (!out) throw std::runtime_error("Unable to write test fixture");
}
bool same(const ProjectData& a, const ProjectData& b) {
  return a.description == b.description && a.stats_label == b.stats_label && a.stats_data == b.stats_data;
}
int main() {
  std::string in = "stats_test_input.csv", out = "stats_test_output.csv";
  ProjectData pd;
  write_fixture(in, "PROJECT,PL/SQL Exam Results\nFred,90\nJim,93\nAnn,97\nIan,98\nSteve F,100\nBruce Scott,99\nTiger,95\nMary,91\nConnor McD,100\nSeyi,96\nHarsh,98\nPeter,89\nDoris,85\nWinston,92\nCharlie,91\nMorse,90\n");
  check(load_data(in,pd), "exam CSV loads");
  check(pd.stats_data.size()==16, "exam count");
  check(mean(pd)==94, "exam mean");
  check(std::abs(stddev(pd)-4.5018514710)<1e-10, "exam sample standard deviation");
  const ProjectData original=pd;
  const std::vector<std::pair<std::string,std::string>> invalid={
    {"invalid numeric label association", "PROJECT,Test\nAlice,bad\nBob,23\n"},
    {"second project", "PROJECT,A\nA,1\nPROJECT,B\nB,2\n"},
    {"numeric suffix", "PROJECT,Test\nA,12abc\n"},
    {"NaN", "PROJECT,Test\nA,nan\n"},
    {"infinity", "PROJECT,Test\nA,inf\n"},
    {"overflow", "PROJECT,Test\nA,1e999\n"},
    {"underflow", "PROJECT,Test\nA,1e-999\n"},
    {"missing header description field", "PROJECT\nA,1\n"},
    {"empty description", "PROJECT,\nA,1\n"},
    {"no header", "A,1\n"},
    {"no observations", "PROJECT,Test\n"},
    {"missing observation", "PROJECT,Test\nA,\n"},
    {"extra field", "PROJECT,Test\nA,1,2\n"},
    {"unterminated quote", "PROJECT,Test\n\"A,1\n"},
    {"characters after quote", "PROJECT,Test\n\"A\"x,1\n"},
    {"reserved prefix", "PROJECT,Test\nProjector,1\n"},
    {"empty file", ""},
    {"data before header", "A,1\nPROJECT,Test\nB,2\n"}
  };
  for (const auto& test : invalid) {
    write_fixture(in,test.second);
    check(!load_data(in,pd) && same(pd,original), test.first+" rejected; existing data retained");
  }
  std::string missing="stats_test_missing.csv";
  std::remove(missing.c_str());
  check(!load_data(missing,pd) && same(pd,original), "missing file retains existing data");
  write_fixture(in,"\xEF\xBB\xBFPROJECT,\"A, B\"\r\n\"Smith, Jane\",1234567.89\r\n\"A \"\"quote\"\"\",0.123456789\r\n\" padded \",-2.5e-3\r\n,0\r\n");
  check(load_data(in,pd), "quoted fields, UTF-8 BOM and CRLF");
  check(pd.description=="A, B" && pd.stats_label==std::vector<std::string>{"Smith, Jane","A \"quote\""," padded ",""}, "quoted text retained");
  check(pd.stats_data==std::vector<double>{1234567.89,0.123456789,-0.0025,0}, "numeric values retained");
  check(save_data(out,pd), "save quoted data");
  ProjectData copy;
  check(load_data(out,copy) && same(pd,copy), "exact C++ double and text round trip");
  write_fixture(in,"project,Single\nA,+12.5");
  check(load_data(in,pd) && pd.stats_data.size()==1 && mean(pd)==12.5, "single observation and case-insensitive header");
  bool threw=false; try { stddev(pd); } catch (const std::domain_error&) { threw=true; }
  check(threw,"sample standard deviation undefined for one observation");
  std::ostringstream capture;
  auto* old=std::cout.rdbuf(capture.rdbuf());
  action_five(pd);
  std::cout.rdbuf(old);
  check(capture.str().find("undefined")!=std::string::npos && capture.str().find("Mean = 12.5")!=std::string::npos, "single observation display does not throw");
  check(save_data(out,pd) && load_data(out,copy) && same(pd,copy), "simple Oracle-style CSV round trip");
  ProjectData broken=pd; broken.stats_label.clear();
  check(!save_data(out,broken) && load_data(out,copy) && same(pd,copy), "invalid save does not overwrite file");
  broken=pd; broken.stats_data[0]=std::numeric_limits<double>::infinity();
  check(!save_data(out,broken), "non-finite save rejected");
  broken=pd; broken.stats_label[0]="PROJECT data";
  check(!save_data(out,broken), "reserved label save rejected");
  check(!save_data("",pd), "invalid output filename rejected");
  std::remove(in.c_str()); std::remove(out.c_str());
  std::cout << "C++ STATS tests: " << passed << " passed, " << failed << " failed\n";
  return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
