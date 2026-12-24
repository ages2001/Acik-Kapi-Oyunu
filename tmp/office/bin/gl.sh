#!/bin/bash
# gl.sh : the OpenGL library again (scratch output)
cd /home/claude/wt/office; REX_DX_SRC=${REX_DX_SRC:-/home/claude/wt/office/src/dx} REX_GL_SRC=/tmp/office/mesa/src2 timeout 590 tools/mkgl.sh ${GLOUT:-/home/claude/wt/office/runtime} 2>&1 | grep -v "tar:" | tail -${1:-40}
