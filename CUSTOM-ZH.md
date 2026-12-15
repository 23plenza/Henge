# Henge 20 秒自动启动与 128 GiB 版（源码，未完成 iOS 构建）

基线 Leviidev/Henge 86c81d05745541f23ee6d1bc8c253d2c689aa5ba。保留上游许可证、Bundle ID、JIT 与 SideStore 打包脚本。

从主页初始化计时，每秒检查一次。保持在 Macs 主页，默认启动最近使用的 Mac，可切换选择。等待前台和原有 JIT 就绪，自动启动每进程最多一次。手动启动、进入机器详情或切换标签会取消本轮自动启动。测试用 Autopilot 优先。

## 迁移旧盘

1. 在旧版中彻底关闭客机，使用 Export 导出整台机器，另存到应用之外，确认备份完整。不要卸载旧版。签名身份或应用标识变化可能导致无法访问旧容器。
2. 新版主页先点 Cancel automatic start，进机器设置的 Storage，确认 Expand disk to 128 GiB。若存在休眠快照，请先恢复并从 macOS 正常关机。新装机器直接使用 128 GiB 稀疏盘。
3. 在支持克隆和原子交换的文件系统中，程序对副本扩容，移动 GPT 备份表并保留分区边界。仅接受标准 128 项、每项 128 字节、512 或 4096 字节扇区的双表 GPT。原盘保留在同一机器目录 disk.before128.img，卸载或删除机器会丢失它。副本后续产生的改动会占用额外空间。若需恢复，优先从独立的整机导出备份恢复。
4. 在虚拟 macOS 终端运行 diskutil list 和 diskutil apfs list。确认约 137.4 GB 的物理盘、系统 APFS 容器对应的 Physical Store 和尾部可用空间。使用 diskutil apfs resizeContainer <实际PhysicalStore标识> limits 查看上限（尖括号部分整体替换）。仅当备份确认、分区表正常且紧邻该分区有空闲空间时，才考虑 diskutil apfs resizeContainer <实际PhysicalStore标识> 0。若有 Recovery 等分区挡在后面，停止，不要删除或移动它们。可改为新建 128 GiB 机器并迁移数据。扩完重新检查容量。
5. 本次没有真实镜像。测试使用合成 GPT 数据，没有覆盖真实 APFS、iOS 克隆交换或真机启动。

## 构建

保留隐藏目录 .github，在自己的 GitHub 仓库 Actions 中运行 Build Henge IPA。成功时下载 Henge-ipa 产物，解压取得 Henge.ipa。自动检查包括包结构、JIT 文件、arm64 和签名。仍需真机验证 SideStore 重签和 JIT。构建环境需要上游 Husk 依赖。
