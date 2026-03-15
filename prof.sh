CPUPROFILE=prog.prof DYLD_INSERT_LIBRARIES=/usr/local/Cellar/gperftools/2.7/lib/libprofiler.dylib ./a.out
pprof --pdf prog prog.prof > prog.pdf
