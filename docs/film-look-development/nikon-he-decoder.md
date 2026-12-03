# Nikon HE RAW support

FilmLab uses the LibRaw 202611 development snapshot at commit
`4ebe3c74767b979d35736d8de029a9ccf594acd3`, pinned by the local vcpkg
overlay and archive hash. LibRaw is available under LGPL 2.1 or CDDL 1.0;
the vcpkg port installs its copyright and license files. See the
[upstream snapshot notes](https://www.libraw.org/node/2882) for supported
cameras and increased memory needs. This is a development snapshot, not a
stable 0.22 release. The project uses the existing LibRaw decoder and camera
matrices, not a custom decoder or invented profile.

Reconfigure both the native and desktop builds after changing the dependency;
the matching headers and DLL must be built and deployed together because the
snapshot changes LibRaw's ABI. The vcpkg configuration in each project points
to the shared overlay.

The original errors were reproduced with `DSC_4233.NEF` (HE*) and
`DSC_0099.NEF` (Nikon Z5 II camera color profile missing). With the snapshot,
both rendered and exported; `DSC_4295.NEF` also rendered. An HE* export was
initially stopped by the existing memory guard during low available memory and
succeeded on retry; the guard was not bypassed. Old Nikon, Panasonic and Canon
RAW previews were also checked; the Nikon and Panasonic previews matched their
previous outputs byte for byte. These samples do not establish support for
every Nikon camera or every compression mode.
