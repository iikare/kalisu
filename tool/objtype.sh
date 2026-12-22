#!/bin/zsh

# purges cached object files when they were built with a different compiler or flags

source ./tool/color.sh

setopt nullglob

echo
if [[ $# -ne 1 ]]
then
  cecho $C_F "need 1 argument, not $#"
  exit 1
fi

flagfile=build/flags.txt
mkdir -p build

if [[ ! -f $flagfile || "$(<$flagfile)" != "$1" ]]
then
  objs=(build/*.o build/*.d)
  if (( $#objs ))
  then
    cecho $C_F "build flags changed - purging cached object files"
    echo
    rm -f $objs
  fi
  echo "$1" > $flagfile
fi
