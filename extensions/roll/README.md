# Roll for Open-XY

Click the white encoder in Project Rename, Save As, or user Sample Rename to
put a short generated name in the stock editor. Click again to try another.
Edit the draft with the stock encoders, then confirm or cancel as usual.

In the name editor, click the light-gray encoder to toggle the device
date prefix and roll a new name. A brief `date on` or `date off` message shows
the active mode. Projects and samples each start undated after boot. Dates use YYMMDD. Dated rolls leave one editor position free (14 characters maximum, including spaces and any pitch token). Samples use short names and retain a standalone pitch token such as a3.

Build with an Open-XY SDK checkout that provides the name-editor command.

    python ../open-xy/sdk.py test --extension .
    python ../open-xy/sdk.py build --extension . --stock-os <stock-os> --out <external-build-dir>

On a device, try two rolls, manual edits and cancel in each of the three name
editors before trying confirm. For Save As, check for one new project only
after confirm. For Sample Rename, use a throwaway user sample with a filename
pitch token and check the new name and pitch. Check project dates with the
device clock set and verify that encoder clicks behave normally outside the
editors.
