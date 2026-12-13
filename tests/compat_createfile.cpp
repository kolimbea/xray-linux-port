// CreateFile with write access on an overlay link writes the game's own copy, never the mod (critic audit).
// Build: clang++ -std=c++20 -Imonolith/src/Common/linux -Imonolith/src/Common/linux/include \
//        -Ibuild/deps/dxvk-native-3.1.1/usr/include/dxvk tests/compat_createfile.cpp \
//        monolith/src/Common/linux/win32_file.cpp monolith/src/Common/linux/path_resolve.cpp -o /tmp/t && /tmp/t $(mktemp -d)
#include "win32_file.h"
#include <cstdio>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
static std::string slurp(const char* p){ std::string s; if(FILE*f=fopen(p,"rb")){char b[256];size_t n;while((n=fread(b,1,sizeof b,f))>0)s.append(b,n);fclose(f);} return s; }
int main(int, char** argv){
  std::string d=argv[1], mod=d+"/mod.bin", lnk=d+"/game.bin";
  FILE* f=fopen(mod.c_str(),"w"); fputs("original",f); fclose(f); symlink(mod.c_str(), lnk.c_str());
  HANDLE h=CreateFile(lnk.c_str(), GENERIC_READ|GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
  CloseHandle(h);
  struct stat sb; lstat(lnk.c_str(),&sb);
  int fails=0;
  if(slurp(mod.c_str())!="original"){printf("FAIL mod changed: %s\n",slurp(mod.c_str()).c_str());++fails;}
  if(!S_ISREG(sb.st_mode)||slurp(lnk.c_str())!="original"){printf("FAIL copy: %s\n",slurp(lnk.c_str()).c_str());++fails;}
  printf(fails?"FAILED\n":"all checks passed\n"); return fails;
}
