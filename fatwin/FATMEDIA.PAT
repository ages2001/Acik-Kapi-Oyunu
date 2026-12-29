--- a/src/NT/fatdisp.c
+++ b/src/NT/fatdisp.c
@@ -357,6 +357,26 @@
         return FAT_STATUS_DISMOUNTED;
     }
 
+    /*
+     * An open on a removable drive: ask the drive whether the medium was
+     * changed. Without a read from the disk nobody notices it, and the
+     * directory of the medium before is shown from the cache (and written
+     * over the new one).
+     */
+    if (Ctx->IrpSp->MajorFunction == IRP_MJ_CREATE &&
+        (RealDevice->Characteristics & FILE_REMOVABLE_MEDIA) &&
+        !(RealDevice->Flags & DO_VERIFY_VOLUME) &&
+        !(Ctx->IrpSp->Flags & SL_OVERRIDE_VERIFY_VOLUME) &&
+        Vcb->VerifyThread != KeGetCurrentThread()) {
+
+        NTSTATUS Check = FatDeviceIoctl(Vcb->TargetDeviceObject, IOCTL_DISK_CHECK_VERIFY,
+                                        NULL, 0, NULL, 0, FALSE, NULL);
+
+        if (Check == STATUS_VERIFY_REQUIRED) {
+            RealDevice->Flags |= DO_VERIFY_VOLUME;
+        }
+    }
+
     if ((RealDevice->Flags & DO_VERIFY_VOLUME) &&
         !(Ctx->IrpSp->Flags & SL_OVERRIDE_VERIFY_VOLUME) &&
         Vcb->VerifyThread != KeGetCurrentThread()) {
