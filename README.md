# BÁO CÁO TIẾN ĐỘ TUẦN 1 — ĐỒ ÁN CUỐI KỲ

> **Học phần:** Cấu trúc dữ liệu và giải thuật (Data Structures and Algorithms – DSA)  
> **Mã lớp học phần:** `DASA240179E_01FIE`  
> **Giảng viên hướng dẫn (GVHD):** ThS. Huỳnh Xuân Phụng  
> **Đề tài:** B-Tree for Disk-Oriented Search  
> **Sinh viên thực hiện:** Phạm Nguyễn Thùy Trâm – MSSV `25110066`  
> **Kho lưu trữ (Repository):** [[nguyentram19052007-collab/BTree-Disk-Oriented-Search-](https://github.com/nguyentram19052007-collab/BTree-Disk-Oriented-Search-)
> **Trạng thái:** Hoàn thành giai đoạn tìm hiểu và lập kế hoạch

## 1. Giới thiệu đề tài

Dự án tập trung xây dựng cấu trúc dữ liệu B-Tree nhằm tối ưu các thao tác tìm kiếm và quản lý dữ liệu trên bộ nhớ ngoài (Disk-Oriented Search).

B-Tree là cây tìm kiếm nhiều nhánh, trong đó mỗi Node có thể chứa nhiều khóa và nhiều con trỏ đến các Node con. Cấu trúc này giúp giảm chiều cao cây, từ đó hạn chế số lần truy cập ổ đĩa khi xử lý dữ liệu lớn.

Hệ thống được tổ chức xoay quanh các thành phần chính:

- **`BTree`**: Quản lý toàn bộ cây và các thao tác `Insert`, `Search`, `Delete`.
- **`BTreeNode`**: Đại diện cho một Node trong cây.
- **`Keys`**: Danh sách khóa được sắp xếp tăng dần.
- **`Children`**: Danh sách con trỏ đến các Node con.
- **`IsLeaf`**: Xác định Node có phải Node lá hay không.

Mục tiêu chính của đề tài là vận dụng kiến thức DSA để xây dựng B-Tree, duy trì tính cân bằng và đánh giá hiệu quả tìm kiếm thông qua số lần truy cập Disk Block. Vòng cuối có 5 yêu cầu bắt buộc:

- **Test suite:** kiểm thử ngẫu nhiên ≥ 10.000 thao tác, kiểm tra bất biến của cây sau mỗi thao tác.
- **Delete:** cài đặt xóa với Redistribution/Merge và đưa vào bộ kiểm thử bất biến.
- **Mô hình I/O:** đo số lần đọc khối của Search/Insert theo `m` và `n` (100.000 – 1.000.000), đối chiếu với công thức chiều cao.
- **Nghiên cứu B+ Tree:** khác biệt cấu trúc với B-Tree (dây chuyền lá, khóa lặp lại).
- **Ứng dụng:** dùng B-Tree làm chỉ mục cho file ≥ 1.000.000 bản ghi, so với quét tuyến tính.

## 2. Các nội dung đã thực hiện trong tuần 1

### 2.1. Phân tích bài toán và lựa chọn cấu trúc dữ liệu

Lựa chọn B-Tree vì cấu trúc này cho phép lưu nhiều khóa trong một Node, duy trì cây cân bằng và giảm số lần truy cập bộ nhớ ngoài so với các cây tìm kiếm thông thường.

Với B-Tree Order 4:

- Mỗi Node có tối đa **4 con**.
- Mỗi Node có tối đa **3 khóa**.
- Các khóa trong Node được sắp xếp tăng dần.
- Tất cả Node lá nằm cùng một mức.

Chiều cao cây với `n` khóa, order `m`, `d = ⌈m/2⌉`: `⌈log_m(n+1)⌉ ≤ h ≤ 1 + log_d((n+1)/2)`. Do đó `Search` tốn tối đa `h = O(log_m n)` lần đọc khối.

### 2.2. Mô phỏng hoạt động bằng tay (Hand Simulation)

Sử dụng B-Tree Order 4 với dãy dữ liệu: `10, 20, 5, 6, 12, 30, 7, 17`. Thực hiện các thao tác:

- **Chèn** `10, 20, 5`: Root đạt tối đa 3 khóa.
- **Chèn** `6`: Tách Root, đưa khóa `10` lên làm Root mới.
- **Chèn** `12, 30, 7`: Tiếp tục bổ sung khóa vào các Node phù hợp.
- **Chèn** `17`: Tách Node con phải, đưa khóa `20` lên Node cha.
- **Xóa** `30`: Thực hiện Redistribution để khôi phục tính chất B-Tree.

Kết quả sau khi chèn: Root `[10, 20]`, các Node con `[5, 6, 7]`, `[12, 17]`, `[30]`.
Kết quả sau khi xóa 30: Root `[10, 17]`, các Node con `[5, 6, 7]`, `[12]`, `[20]`.

```text
Sau khi chèn:                Sau khi xóa 30:
       [10 20]                      [10 17]
      /   |   \                    /   |   \
[5 6 7] [12 17] [30]         [5 6 7]  [12]  [20]
```
### 2.3. Lập kế hoạch kiểm thử (Test Plan)

Xác định các trường hợp cần kiểm tra:

- **Insert:** Chèn dữ liệu tăng dần, giảm dần và gây Split.
- **Search:** Tìm khóa tồn tại và không tồn tại.


# BÁO CÁO TIẾN ĐỘ TUẦN 2 — ĐỒ ÁN CUỐI KỲ

**Trạng thái:** Hoàn thành giai đoạn triển khai các chức năng cơ bản của B-Tree bằng C++.

## 1. Các nội dung đã triển khai trong mã nguồn (Tuần 2)

Dựa trên kết quả mô phỏng B-Tree bằng tay ở tuần 1, tiến hành chuyển đổi thuật toán thành chương trình C++.

Các chức năng chính đã triển khai:

- **Insert & Split:** Chèn khóa vào cây, tự động tách Node khi vượt quá số khóa tối đa và đẩy khóa trung vị lên Node cha.
- **Search:** Tìm kiếm khóa trong cây bằng cách xác định vị trí phù hợp trong từng Node.
- **Delete:** Xóa khóa tại Node lá hoặc Node trong, xử lý trường hợp Root thay đổi.
- **Redistribution:** Mượn khóa từ Node anh em thông qua Node cha khi Node bị thiếu khóa.
- **Merge:** Gộp các Node khi không thể thực hiện Redistribution.
- **In-order Traversal:** Duyệt cây và xuất các khóa theo thứ tự tăng dần.
- **Validate:** Kiểm tra các tính chất cơ bản của B-Tree sau khi thực hiện thao tác.

Ngoài ra, xây dựng lớp `Disk` để mô phỏng việc quản lý Disk Block và thống kê số lần đọc/ghi, làm nền tảng cho phần đánh giá Disk I/O ở các giai đoạn tiếp theo.

## 2. Thiết kế cấu trúc chương trình

Chương trình được tổ chức thành các thành phần chính:

| Thành phần | Chức năng |
|---|---|
| `BTreeNode` | Lưu trữ khóa, Node con và trạng thái Node lá. |
| `BTree` | Quản lý Root và các thuật toán Insert, Search, Delete. |
| `Disk` | Mô phỏng Disk Block và thống kê I/O. |

**Sơ đồ UML Class Diagram:**

<img width="2000" height="2828" alt="image" src="https://github.com/user-attachments/assets/1a069c7b-45f0-4525-bb6f-6a0ad78dc8ef" />

**Các mối quan hệ chính:**

- `BTree` quản lý Root và các Node trong cây.
- `BTreeNode` chứa danh sách khóa và liên kết đến các Node con.
- `Disk` hỗ trợ quản lý Block và theo dõi hoạt động đọc/ghi.

Với B-Tree Order 4, mỗi Node có tối đa 3 khóa và 4 Node con.

## 3. Kết quả kiểm thử thực nghiệm

Sử dụng dữ liệu mô phỏng ở tuần 1:

`10, 20, 5, 6, 12, 30, 7, 17`

**Test Case 1 – Insert và Split:**

Sau khi chèn toàn bộ dữ liệu, cây thu được:

```text
          [10 20]
         /   |   \
    [5 6 7] [12 17] [30]
```

**Test Case 2 – Search:**

- Search(17): Found.
- Search(99): Not Found.

**Test Case 3 – Delete và Redistribution:**

Thực hiện `Delete(30)`, cây sau khi xóa:

```text
          [10 17]
         /   |   \
    [5 6 7]  [12]  [20]
```

**Kết quả In-order:**

```text
5 6 7 10 12 17 20
```

Kết quả chương trình được đối chiếu với mô phỏng bằng tay ở tuần 1 và cho kết quả tương ứng.

