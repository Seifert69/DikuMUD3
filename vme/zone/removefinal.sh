#!/bin/bash
# The 2020 conversion of the old colour codes (&n, &x, &c+w) in the zones to HTML, kept for
# reference. fixhtml isn't built by make: cc -o ../bin/fixhtml ../src/defcomp/fixhtml.c

for filename in ./*.zon; do
    echo $filename
    cat $filename | ../bin/fixhtml > $filename.new
done

echo "Done. All .new zones are now completely fixed"
