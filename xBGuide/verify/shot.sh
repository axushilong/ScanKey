#!/bin/bash
# 用法: ./shot.sh <svg文件名不带扩展名> <宽> <高>  (自动按 125% 系统缩放放大窗口以完整显示 SVG)
SVG="D:/git/ScanKey/xBGuide/svg/$1.svg"
OUT="D://git//ScanKey//xBGuide//verify//shots//$1.png"
W=$(( ($2 * 125) / 100 + 30 ))
H=$(( ($3 * 125) / 100 + 30 ))
"/c/Program Files (x86)/Microsoft/Edge/Application/msedge.exe" --headless=new --disable-gpu --hide-scrollbars --window-size=$W,$H --screenshot="$OUT" "file:///$SVG" >/dev/null 2>&1
echo "shot $1 ($W x $H)"
