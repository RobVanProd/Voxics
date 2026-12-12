#!/usr/bin/env python3
"""Generate a small time-step diagnostic using stock WorldConfig and observe.cpp.

This is not an entry point for a qualifying run. The four-substep reference,
the measured dt, and every other engine setting are unchanged.
"""
import hashlib
from pathlib import Path

from verify import require


src = Path(__file__).with_name("observe.cpp").read_bytes()
require(hashlib.sha256(src).hexdigest() ==
        "eb8a703d8c3978e18331a987ab0247895fb0a6566d626add2133934bdf6e60b6", "stock observer")
s = src.decode("ascii")
s = s.replace("void observe(const Selection& selection,unsigned threads)",
              "void observe(const Selection& selection,unsigned threads,unsigned substeps)")
s = s.replace("    config.friction=.7;", "    config.substeps=substeps;\n    config.friction=.7;")
s = s.replace("    if(argc==3 &&", "    if(argc==4 &&")
s = s.replace("            observe(test,argv[2][0]-'0');", """            const unsigned steps=std::stoul(argv[3]);
            if(steps!=4 && steps!=8 && steps!=16 && steps!=32)
                throw std::runtime_error("invalid diagnostic subdivisions");
            Selection extended=test;
            if(extended.ticks==34)extended.ticks=60;
            if(extended.name=="full")throw std::runtime_error("compact checks only");
            observe(extended,argv[2][0]-'0',steps);""")
s = s.replace("full 1|4", " 1|4 4|8|16|32")
print(s, end="")
