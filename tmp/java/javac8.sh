#!/bin/bash
# javac8.sh SOURCE TARGET OUTDIR files... : the compiler of JDK 8 (levels 1.3 to 8, class files from 1.1)
s=$1; t=$2; o=$3; shift 3
env -u JAVA_TOOL_OPTIONS -u _JAVA_OPTIONS java --limit-modules java.base,java.logging,java.xml,java.compiler -cp /tmp/java/jdk8/tools.jar com.sun.tools.javac.Main -XDignore.symbol.file -nowarn -source $s -target $t -bootclasspath /tmp/java/jdk8/rt.jar:/tmp/java/jdk8/jce.jar:/tmp/java/jdk8/jsse.jar -encoding UTF-8 -d $o "$@"
