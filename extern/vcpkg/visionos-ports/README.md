# visionOS vcpkg overlays

Cesium enables these overlays only when targeting visionOS. Both ports are
copied from vcpkg baseline `56bb2411609227288b70117ead2c47585ba07713`.

- OpenSSL adds the missing visionOS Configure branch.
- curl uses its pipe fallback because `pipe2` was added in visionOS 27.0,
  after the deployment minimum.

See `LICENSE.vcpkg.txt` for the upstream port license.
