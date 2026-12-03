# NI Editor — Bản thiết kế

Ngày: 30/11/2026 · Dành cho: phòng hậu kỳ Namitaly Studio / phim trường Glow House

## 1. Mục đích và lý do

Phòng hậu kỳ cần một công cụ riêng theo style của studio. Capture One hiện thiếu ba thứ: khớp màu theo ảnh mẫu, bộ preset dễ dùng kiểu Xingtu và công cụ decor/thiết kế. App mới gồm ba phần:

1. **Thiết kế:** decor chữ lên ảnh, ghép ảnh, behind the scenes, bài đăng mạng xã hội, thiết kế album.
2. **Chỉnh RAW:** bộ công cụ chỉnh ánh sáng và màu đầy đủ, bố cục và cách thao tác giống Capture One. Xuất file chuẩn để hậu kỳ trên Photoshop và in khổ lớn.
3. **Khớp màu và preset:** đưa ảnh mẫu vào, app tự tạo một lớp điều chỉnh bằng chính các thanh trượt để khớp ánh sáng và màu. Có thư viện preset chạm một lần là áp.

Tên app: **NI Editor**.

Studio đã chọn **làm app riêng hoàn toàn, tự xây bộ xử lý RAW**, không chạy kèm Capture One. Thứ tự làm do studio chọn: **thiết kế trước**.

## 2. Bối cảnh sử dụng

- Quy trình hiện tại: thợ chụp chọn JPEG trong Adobe Bridge → app Copy RAW chép RAW tương ứng → chỉnh màu → Photoshop → in hoặc đăng.
- Máy tính: phòng hậu kỳ dùng Windows, ảnh lưu trên NAS. Có cả bản Mac.
- Card đồ họa: từ GTX 1650 (4GB bộ nhớ đồ họa) trở lên, phổ biến là đời mới hơn 1–2 thế hệ.
- Máy ảnh: Canon và Sony, các đời từ khoảng Sony A7 III / A7R IV và Canon EOS R tương ứng trở lên (theo lời studio: "từ R4 Mark 3 trở lên"). Profile màu riêng sẽ làm cho đúng những thân máy studio đang có khi bắt đầu GĐ2.
- Người dùng là thợ hậu kỳ đã quen Capture One và Photoshop. Giao diện bằng tiếng Việt.

## 3. Mục tiêu, ngoài phạm vi, điều không được xảy ra

**Mục tiêu**
- Thiết kế nhanh từ các mẫu có sẵn theo phong cách cưới. Chữ sửa được hết, chất lượng ảnh giữ nguyên.
- Chỉnh RAW Canon/Sony với chất lượng đủ cho in khổ lớn. Màu hiển thị khớp với Photoshop.
- Xuất file đầy đủ như Process Recipe của Capture One, theo các hệ màu chuẩn.
- Khớp màu theo ảnh mẫu, kết quả là các thanh trượt sửa tay được.
- Preset dễ dùng như app điện thoại.

**Ngoài phạm vi (không làm)**
- Không đọc hay ghi session/catalog hoặc style của Capture One.
- Không làm retouch da, liquify hay xóa vật thể. Những việc này vẫn làm trên Photoshop.
- Không làm bản điện thoại, không lưu trữ đám mây.
- Không làm quản lý thư viện ảnh lớn kiểu catalog. App làm việc theo thư mục.

**Điều không được xảy ra (dù app vẫn "chạy")**
- Ảnh bị giảm chất lượng khi ghép hoặc xuất: nén lại nhiều lần, phóng to quá mức mà không cảnh báo.
- Màu trong app lệch với Photoshop, hoặc file xuất sai/thiếu profile màu.
- Chữ tiếng Việt bị lỗi dấu, hoặc font không có quyền dùng thương mại.
- App giật, chậm với file RAW 60MP mở từ NAS.
- Sao chép logo, icon hay mẫu của Capture One, Canva, Xingtu hoặc bên khác. Bố cục giao diện tương tự thì được.
- Ghi đè hay sửa file gốc.

## 4. Ràng buộc

- Hệ điều hành: Windows 10/11 (ưu tiên) và macOS (Apple Silicon).
- RAW: Canon (.CR3, .CR2) và Sony (.ARW). File lớn nhất khoảng 61MP (Sony A7R IV/V).
- Phải chạy mượt trên card GTX 1650 với 4GB bộ nhớ đồ họa. Ảnh lớn được xử lý theo từng ô (tile), không nạp nguyên ảnh độ chính xác cao vào bộ nhớ đồ họa một lần.
- Quản lý màu chuẩn ICC: đọc profile nhúng trong ảnh, hiển thị theo profile màn hình, xuất sRGB, Adobe RGB (1998) và ProPhoto RGB ở 8 hoặc 16-bit.
- Font: chỉ dùng font có giấy phép cho phép dùng thương mại và đóng gói kèm app (ví dụ SIL OFL), đủ dấu tiếng Việt.
- Mọi mẫu thiết kế, họa tiết và preset khởi đầu đều tự làm mới.
- Không bao giờ sửa file gốc. Chỉnh sửa lưu riêng (sidecar hoặc file dự án).

## 5. Các hướng đã cân nhắc

1. **App riêng hoàn toàn, tự xây bộ xử lý RAW — ĐÃ CHỌN.** Toàn quyền kiểm soát. Khớp màu chính xác vì app nắm cách tính của từng thanh trượt. Không phụ thuộc Capture One. Đổi lại khối lượng việc lớn nhất, và phải làm profile màu riêng cho từng đời máy. Màu nền RAW sẽ chuẩn nhưng không trùng 100% với Capture One.
2. **Công cụ chạy kèm Capture One** (sinh style cho Capture One, decor riêng). Nhanh hơn và giữ chất lượng RAW của Capture One. Không chọn vì khớp màu chỉ gần đúng (cách tính của Capture One không công khai), vẫn phụ thuộc Capture One, và không phải "công cụ riêng" như studio muốn.
3. **Hướng 1 chia giai đoạn có bản dùng sớm.** Studio chọn hướng 1. Việc xây vẫn theo giai đoạn (mục 6), và mỗi giai đoạn bàn giao bản dùng được.

## 6. Giai đoạn

| Giai đoạn | Nội dung | Ghi chú |
|---|---|---|
| **GĐ1 — Thiết kế** | Decor chữ, ghép ảnh/BTS, mạng xã hội, album; bộ font; kho mẫu; xuất file | Làm trên JPEG/TIFF/PNG. Studio ưu tiên làm trước |
| **GĐ2 — Chỉnh RAW** | Đọc RAW, bộ công cụ chỉnh, duyệt thư mục, xuất file theo công thức | Ảnh từ GĐ2 gửi thẳng sang phần thiết kế |
| **GĐ3 — Khớp màu và preset** | Khớp màu theo ảnh mẫu, đồng bộ cả bộ, thư viện preset kiểu Xingtu | Dùng lại các thanh trượt của GĐ2 |

Mỗi giai đoạn được phòng hậu kỳ dùng thử trên ảnh thật trước khi sang giai đoạn sau.

## 7. GĐ1 — Thiết kế

Ảnh đầu vào của GĐ1: JPEG, TIFF (8/16-bit), PNG. File PSD nên được lưu ra TIFF/JPEG trước khi đưa vào. Đây là quyết định của người viết, có thể bổ sung đọc PSD sau.

### 7.1 Loại sản phẩm và khổ
- **Decor chữ lên ảnh:** khổ theo đúng ảnh gốc, giữ nguyên độ phân giải.
- **Ghép ảnh / behind the scenes:** bố cục 2–9 ảnh. Viền, khoảng cách, bo góc và nền (màu, ảnh mờ, texture giấy) đều tùy chỉnh.
- **Mạng xã hội:** 1:1 (1080×1080), 4:5 (1080×1350), 9:16 (1080×1920). Có tùy chọn xuất gấp đôi để nét hơn.
- **Album:** dàn trang đôi nhiều trang. Khổ có sẵn ưu tiên **25×30 cm** và **30×40 cm** (cả hướng dọc và ngang; trang đôi tương ứng gấp đôi chiều ngang), thêm các khổ phổ biến khác và ô nhập khổ tùy chỉnh (cm), 300 DPI. Có đường lề xén (bleed), vùng an toàn và đường gáy giữa trang đôi. Thêm, xóa, đổi thứ tự trang được.
- Khổ tùy chỉnh cho mọi loại.

### 7.2 Kho mẫu (bộ khởi đầu, sẽ bổ sung dần)
Studio muốn càng nhiều mẫu càng tốt. Mục tiêu tối thiểu cho bản đầu (con số do người viết đề xuất), sau đó bổ sung đều đặn:
- 120 cụm chữ decor: tiếng Anh ("Our Wedding", "Save the Date", "Just Married", "Love Story", "Forever"…) và tiếng Việt (câu chữ về tình yêu, trăm năm, ngày chung đôi…), tên cô dâu & chú rể, ngày cưới, monogram chữ cái đầu. Nhiều kiểu trình bày: một dòng, nhiều dòng, phối 2–3 font, kèm họa tiết.
- 100 bố cục ghép ảnh / BTS (1–9 ảnh, nhiều tỉ lệ khung).
- 60 mẫu bài đăng mạng xã hội (1:1, 4:5, 9:16).
- 80 mẫu trang album, đơn và đôi, cho khổ 25×30 và 30×40 (tự co giãn sang khổ khác).
- Mẫu được dựng theo tỉ lệ nên tự thích ứng khi đổi khổ, không phải làm lại cho từng khổ.
- Họa tiết trang trí vector tự vẽ: đường kẻ, khung, hoa lá, monogram.

Mẫu được phân nhóm (Album, Ghép ảnh, Mạng xã hội, Chữ decor) và lọc theo số ảnh hoặc hướng ảnh. Studio lưu được thiết kế của mình thành mẫu mới.

### 7.3 Ảnh trong khung
- Thả ảnh vào khung, app tự lấp đầy khung. Có nhận diện khuôn mặt để không cắt mất mặt. Đây chỉ là gợi ý ban đầu.
- **Tự cắt ảnh theo ý muốn (bắt buộc):**
  - Ngay trong khung: kéo để dời, cuộn hoặc thanh trượt để phóng, xoay tự do. Nhấp đúp vào ảnh để thấy toàn bộ ảnh gốc mờ phía ngoài khung, dễ chọn vùng cắt.
  - Công cụ cắt riêng: cắt tự do hoặc theo tỉ lệ (1:1, 4:5, 2:3, 3:4, 16:9, 9:16, tỉ lệ khung, tùy chỉnh), có lưới 1/3, lật ngang/dọc, cân thẳng ảnh.
  - Thay đổi được khung (kéo giãn, đổi kích thước) chứ không chỉ ảnh bên trong.
  - Vùng cắt không phá hủy: lúc nào cũng mở lại và cắt khác được, ảnh gốc giữ nguyên.
- Kéo thả để đổi ảnh giữa hai khung.
- **Tự dàn album:** chọn nhiều ảnh, app gợi ý dàn trang theo hướng ảnh (dọc/ngang) và số lượng.
- **Cảnh báo độ phân giải:** nếu ảnh trong khung bị phóng đến mức độ phân giải in thực tế dưới 300 DPI (đỏ khi dưới 200), app hiện cảnh báo.

### 7.4 Chữ
- **Vị trí và kích thước chữ hoàn toàn tự do:** kéo chữ đến bất kỳ đâu, kéo góc để phóng/thu, kéo cạnh để đổi bề rộng khung chữ, núm xoay để xoay. Có đường gióng tự hít khi canh giữa hoặc canh theo chữ/ảnh khác (giữ Alt để tắt), phím mũi tên để nhích từng chút, ô nhập số chính xác. Đổi thứ tự lớp (chữ trên/dưới ảnh), khóa, ẩn, nhóm nhiều chữ để di chuyển cùng nhau.
- Bấm vào chữ để sửa trực tiếp. Chỉnh được font, cỡ, màu, giãn chữ, giãn dòng, căn lề, độ mờ, bóng và viền nhẹ, xoay.
- **Thông tin cặp đôi:** nhập tên cô dâu, tên chú rể, ngày cưới, địa điểm một lần, và mọi mẫu, mọi trang album tự điền theo. Vẫn sửa riêng từng chỗ được.
- Gắn logo Namitaly / Glow House (tùy chọn) với vị trí và độ mờ chỉnh được.

### 7.5 Font
- Cài sẵn bộ font chọn lọc từ Google Fonts (giấy phép SIL OFL), chỉ lấy font hiển thị đủ dấu tiếng Việt. Chia thành các nhóm: Viết tay/Thư pháp, Có chân sang trọng, Hiện đại không chân, Trang trí.
- Danh sách font hiển thị bằng chính font đó. Có ô gõ thử, nút yêu thích, font dùng gần đây.
- Nhập thêm font .ttf/.otf mà studio sở hữu.

### 7.6 Chất lượng và xuất file
- Không phá hủy: thiết kế chỉ liên kết tới ảnh gốc (đường dẫn trên NAS), không nhúng và không nén lại ảnh. Khi xuất, app dựng từ ảnh gốc đúng độ phân giải đích, mỗi ảnh chỉ nén đúng một lần.
- Định dạng xuất: JPEG (chọn chất lượng), PNG, TIFF 8/16-bit, PDF in (nhúng font, có lề xén) cho album.
- Hệ màu: giữ profile gốc của ảnh. Xuất sRGB cho mạng xã hội, Adobe RGB hoặc profile tùy chọn cho in.
- Xuất hàng loạt: tất cả trang album hoặc nhiều thiết kế cùng lúc. Đặt tên theo mẫu.
- File dự án gọn nhẹ: dữ liệu bố cục kèm đường dẫn ảnh. Nếu ảnh bị di chuyển, app cho chỉ lại đường dẫn.

## 8. GĐ2 — Chỉnh RAW

### 8.1 Đọc và hiển thị
- Đọc RAW bằng LibRaw (CR3, CR2, ARW). Dùng thuật toán giải mã chất lượng cao, ưu tiên độ nét chi tiết cho in lớn.
- Khi duyệt, hiện ngay ảnh JPEG nhúng sẵn trong RAW. Tạo bản xem trước lưu đệm trên máy để không phải đọc lại từ NAS.
- Toàn bộ xử lý ở độ chính xác số thực, trong không gian màu rộng. Hiển thị theo profile màn hình.
- **Profile máy ảnh:** mặc định dùng ma trận màu chuẩn của từng đời máy. Sau đó làm profile riêng bằng bảng ColorChecker chụp từ chính máy của studio, dưới đèn studio Glow House.

### 8.2 Bộ công cụ (bố cục bảng công cụ giống Capture One, icon và thương hiệu tự làm)
- Cân bằng trắng: Kelvin, Tint, ống hút, chọn theo tông da.
- Phơi sáng: Exposure, Contrast, Brightness, Saturation.
- High Dynamic Range: Highlights, Shadows, White, Black.
- Levels và Curves (RGB, Luma, R, G, B).
- Color Balance 3 vùng (tối, trung, sáng) và Master.
- Color Editor: chỉnh nhanh theo dải màu (HSL), chế độ nâng cao chọn màu bằng ống hút, đồng nhất tông da.
- Clarity / Structure, Sharpening, Noise Reduction.
- Ống kính: méo hình, viền tối, viền màu (dữ liệu ống kính Lensfun).
- Crop, xoay, cân đường chân trời. Vignette, film grain.
- **Lớp và mask:** cọ vẽ, gradient thẳng, gradient tròn, chọn theo vùng sáng. Mỗi lớp có bộ công cụ và độ mờ riêng.
- Sao chép/dán điều chỉnh, áp cho nhiều ảnh. Lịch sử hoàn tác. So sánh trước/sau.

### 8.3 Duyệt và lưu
- Duyệt theo thư mục (trên NAS), lưới thumbnail, sao và nhãn màu.
- Điều chỉnh lưu trong file đi kèm đặt cạnh RAW. Không bao giờ sửa RAW.

### 8.4 Xuất file (giống Process Recipe)
- Nhiều công thức xuất chạy cùng lúc, chạy nền trong khi vẫn làm việc.
- Định dạng: JPEG, TIFF 8/16-bit, PSD (một lớp), PNG.
- Hệ màu: sRGB, Adobe RGB, ProPhoto RGB hoặc profile ICC bất kỳ.
- Kích thước: gốc, cạnh dài, phần trăm, DPI. Làm nét đầu ra. Giữ hoặc lược metadata. Đặt tên và chọn thư mục đích theo mẫu.
- Gửi ảnh đã chỉnh thẳng sang phần thiết kế.

## 9. GĐ3 — Khớp màu và preset

### 9.1 Khớp màu theo ảnh mẫu
- Chọn ảnh mẫu (JPEG, TIFF hoặc RAW đã chỉnh). App phân tích cân bằng trắng, phân bố sáng tối, tương phản và màu theo từng vùng (da, vùng sáng, vùng tối, các dải màu chính).
- App tính ra giá trị các thanh trượt sẵn có (White Balance, Exposure, Curves, Color Balance, Color Editor) và đặt vào **một lớp riêng tên "Khớp màu"**, kèm thanh cường độ 0–100%. Thợ chỉnh tay tiếp trên lớp đó được.
- Tùy chọn **ưu tiên da**: giữ tông da tự nhiên, không để màu nền kéo lệch da.
- **Đồng bộ cả bộ ảnh:** chọn một ảnh chuẩn đã chỉnh, app khớp các ảnh khác cùng bối cảnh theo ảnh đó, có tính đến chênh lệch sáng giữa các ảnh.

### 9.2 Preset kiểu Xingtu
- Lưới preset hiển thị xem trước trên chính ảnh đang chỉnh. Chạm một lần để áp, có thanh cường độ.
- Phân nhóm (ví dụ Trong trẻo, Hàn Quốc, Film, Ngoài trời, Studio Glow House…). Có yêu thích.
- Preset luôn là giá trị thanh trượt, không phải bộ lọc hộp đen, nên áp xong vẫn chỉnh lại được.
- Bộ preset khởi đầu do người làm app tạo. Studio lưu style riêng của mình.
- Thư mục style dùng chung trên NAS để mọi máy trong phòng dùng cùng một bộ style.

## 10. Hướng kỹ thuật (quyết định của người viết, có thể đổi khi lập kế hoạch)

- Lõi xử lý bằng C++ dùng LibRaw (RAW), LittleCMS (quản lý màu), Lensfun (ống kính). Xử lý ảnh trên GPU.
- Giao diện Qt 6: chạy được cả Windows và Mac, hiển thị chữ tiếng Việt chuẩn, xuất PDF được.
- Tốc độ: khi kéo thanh trượt, xử lý ở độ phân giải màn hình để phản hồi tức thì. Chỉ xử lý đủ độ phân giải khi phóng 100% hoặc xuất file. Đọc trước ảnh kế tiếp. Dùng nhiều luồng.
- Đóng gói thành bộ cài cho Windows và Mac, cài trên nhiều máy của phòng.

## 11. Tiêu chí nghiệm thu

- **Màu:** cùng một ảnh JPEG/TIFF mở trong app và Photoshop trên cùng màn hình phải khớp (sai lệch ΔE < 1 trên ảnh thử). File xuất mở trong Photoshop phải nhận đúng profile.
- **Chất lượng thiết kế:** ảnh trong file xuất có độ phân giải đúng như tính toán, không có nén lại thừa. Mọi font cài sẵn hiển thị đủ dấu tiếng Việt trên câu thử chứa đầy đủ dấu.
- **RAW:** so với Capture One trên cùng file ở 100% thì độ nét tương đương. Màu bảng ColorChecker sau khi có profile riêng nằm trong sai lệch chấp nhận được.
- **Tốc độ (mục tiêu đề xuất):** mở một RAW 61MP để xem trong khoảng 2 giây; kéo thanh trượt mượt, không giật.

## 12. Quyết định đã chốt (30/11/2026)

- Studio duyệt bản thiết kế. **Làm phần thiết kế (GĐ1) trước.** Phần chỉnh màu (GĐ2, GĐ3) sẽ bàn lại chi tiết sau khi GĐ1 xong; mục 8–9 chỉ là định hướng.
- Không có yêu cầu riêng của nhà in: dùng mặc định lề xén 3 mm, 300 DPI, Adobe RGB cho file in.
- Card đồ họa từ GTX 1650 trở lên; album chủ yếu 25×30 và 30×40; tên app NI Editor.

## 13. Phần để người làm tự quyết

- Thuật toán giải mã RAW, cấu trúc pipeline GPU, định dạng file đi kèm và file dự án.
- Danh sách font cụ thể (theo tiêu chí mục 7.5).
- Cách thể hiện chi tiết của từng mẫu thiết kế và preset khởi đầu (theo phong cách cưới).
- Thuật toán khớp màu cụ thể (miễn là đầu ra là các thanh trượt sửa được).

## 14. Điều chỉnh phong cách (01/12/2026, theo yêu cầu studio)

- Studio chủ yếu làm trên **nền trắng**: mọi mẫu ghép ảnh, mạng xã hội, album dùng nền trắng (vẫn đổi nền bằng tay được).
- **Bỏ họa tiết sến** (trái tim, nhẫn, lấp lánh, hoa lá, đường uốn lượn, monogram vòng nguyệt quế). Bộ họa tiết chỉ còn đường kẻ mảnh, khung trơn và vài dấu nhỏ.
- **Chữ decor theo bố cục Hàn – Trung** (tham khảo Xiaohongshu, Instagram): chữ tiếng Anh, không dùng câu tiếng Việt trong mẫu; chữ Trung/Hàn làm điểm nhấn khi hợp lý (dọc, 囍, câu ngắn kèm dịch tiếng Anh). Tên cô dâu chú rể vẫn hiển thị đủ dấu tiếng Việt.
- Thêm font Hàn/Trung (Gowun Batang, Nanum Myeongjo, Noto Serif KR/SC, Gowun Dodum, ZCOOL XiaoWei, Ma Shan Zheng) trong nhóm "Hàn/Trung"; các font này không bắt buộc có dấu tiếng Việt.
- Chữ Trung/Hàn không chỉ về cưới: thêm thơ tình cổ Trung Quốc (đã hết bản quyền, kèm tác giả và dịch tiếng Anh), câu tâm trạng/nhiếp ảnh tiếng Trung, tiếng Hàn tự viết, câu tiếng Anh kiểu nhiếp ảnh. Không dùng lời bài hát hay tên phim có bản quyền.
- Bố cục mới: poster phim (dòng tên, tiêu đề, phụ đề Trung/Hàn, dòng công chiếu, cụm credit), poster teaser, poster triển lãm ảnh, nhật ký ảnh (thông số máy, số khung, tem ngày), thẻ trích dẫn, nhãn cuộn phim; poster đè lên ảnh cho mạng xã hội và poster ảnh nền trắng cho ghép ảnh.

### 14.x Thương hiệu và bộ mẫu tối giản (2026-12-01)
- Biến mới `{{studio}}` (mặc định NAMITALY STUDIO) và `{{set}}` (mặc định GLOW HOUSE), lưu trong file thiết kế, sửa trong hộp "Thông tin cặp đôi & thương hiệu". Để trống thì dòng thương hiệu ẩn.
- Dòng thương hiệu luôn nhỏ: chữ sans in hoa giãn rộng, màu xám nhạt, không quá một nửa cỡ chữ chính (test_style_minimal kiểm tra).
- Có trên mẫu chữ tối giản, poster, ghép ảnh có lề trắng, mạng xã hội; album chỉ ở trang mở đầu, trang kết, trang chữ và trang triển lãm.
- Nhóm "tối giản": nhãn triển lãm, câu thì thầm, dòng chỉ mục, nhãn kẻ mảnh Trung/Hàn, chữ ký góc, ngày làm tiêu đề, chữ dọc, chú thích Hàn, tên chữ nhỏ; ảnh kiểu triển lãm (ảnh chiếm ≤ 70% trang), hai ảnh so le, ba ảnh nhỏ, tờ thử ảnh, câu chữ + ảnh nhỏ.

### 14.y Bộ phóng sự cưới (2026-12-01)
- Tag "phóng sự": kể chuyện theo mốc giờ trong ngày (06:30 The Morning → 22:00 Into the Night, gồm Betrothal Gifts, The Procession, Ancestral Rites, Tea Ceremony của đám cưới Việt), chữ Trung/Hàn đi kèm (婚礼纪实, 본식 스냅…).
- Chữ: giờ + khoảnh khắc, chương (Chapter 01), tiêu đề trong khung ngắm, nhãn 본식 스냅/婚礼纪实, tem ngày cam kiểu máy ảnh, dòng thời gian cả ngày.
- Ảnh: chuỗi 3 khoảnh khắc có giờ từng giây/phút, lưới dòng thời gian, khung ngắm REC, ảnh lớn + dải phim, trang nhật báo ngày cưới, bìa và slide carousel 01/10, story dòng thời gian; album mở chương, chuỗi 3 ảnh, 6 khoảnh khắc trong ngày.
- Decor nhóm "reportage": khung ngắm, dấu cắt, trục thời gian ngang/dọc, mép phim, điểm lấy nét, chấm REC.

## 15. Đợt nâng cấp giao diện và quy trình decor (2026-12-02)
Phản hồi sau khi dùng thử bản 0.1.0, đã chốt với chủ studio:
- Giao diện tối kiểu Lightroom/Capture One, biểu tượng, canvas vẽ bằng GPU, màn hình chào, thông báo nhỏ góc màn hình.
- Kéo thả ảnh/thư mục vào khay và vào canvas (thả vào khung = thay ảnh, thả chỗ trống = thêm ảnh).
- Khay ảnh ở dưới: bấm ảnh để mở; "Lưu & ảnh tiếp" (Ctrl+Enter) xuất JPG chất lượng cao vào thư mục con "Namitaly Decor" cạnh ảnh gốc, tên <tên gốc>_decor.jpg, kèm file thiết kế để mở lại; xuất chạy nền; ảnh đã xong có dấu tích.
- "Đồng bộ": chọn ảnh trong khay → nhận cùng phần decor (chữ, decor) của ảnh đang mở theo vị trí tương đối.
- Bảng thuộc tính đầy đủ luôn mở: X/Y/W/H/xoay dạng số + kéo, khóa tỉ lệ; chữ đầy đủ; bảng chọn màu HSV + HEX/RGB + ống hút + màu thương hiệu + màu gần đây; thanh công cụ nổi cạnh chữ đang chọn.
- Chữ decor làm lại toàn bộ: phong cách studio cưới Việt/Hàn/Trung (Xiaohongshu, Pinterest, Instagram), nội dung tự viết lại để không trùng; không dùng tên dâu rể/ngày cưới; tên studio = NAMITALY, chữ lớn phù hợp = GLOW HOUSE; mỗi dòng là thành phần riêng trong một nhóm: bấm chọn cả cụm, thu phóng cả cụm (cỡ chữ theo), bấm đúp chọn từng dòng.
- Mẫu yêu thích, tìm kiếm + lọc mẫu, rê chuột xem thử mẫu trên ảnh.
- Lưới căn chỉnh (1/3, giữa, lưới tùy chỉnh, vùng an toàn Instagram/TikTok), đường gióng có khoảng cách.
- Xuất nhanh: In ấn, Facebook, Instagram 4:5, Story 9:16, Ảnh gốc.
- Bảng lớp, Ctrl+K, bảng phím tắt, menu chuột phải (căn đều, phân bố, thứ tự, khóa), giữ "\" so trước/sau, F toàn màn hình.
- Bỏ: gợi ý màu chữ theo ảnh.

## 16. Cập nhật mẫu 12/2026 — tham khảo fanpage phóng sự cưới Việt Nam và Tizino Design

- Khổ mới: Album 25×35 (dọc/ngang), bài "truyền thông" dọc 2:3 (1080×1620).
- Chữ: nhóm mới "Nghi lễ" (Tea Ceremony, The Engagement, Welcoming the Bride, Family Blessing, Wedding Ceremony, The Reception…) — vẫn theo quy tắc chỉ tiếng Anh, điểm nhấn 囍 / chữ Hàn–Trung; thêm 26 mẫu phóng sự (thẻ chương có giờ, nhãn cuộn phim, masthead tài liệu).
- Bố cục: bìa truyền thông, ảnh lớn + hàng ảnh nhỏ, lưới phóng sự 6–12 ảnh, ba dải ảnh, dòng thời gian, dải phim dọc; contact sheet, instax, bento, tạp chí phóng sự; bìa album (trang đơn + bìa trải) và 10 trải phóng sự cho mọi khổ album.
- Mọi mẫu đều tự dựng, nền trắng, mỗi ký tự có trong font của nó (kiểm tra tự động).

## 17. Bố cục chữ đa dạng (12/2026)

Phản hồi: chữ decor chỉ xoay quanh một khuôn (dòng lớn ở giữa + dòng in hoa + chữ ký). Bổ sung 16 bố cục, mỗi bố cục 8 hình (lật trái/phải, đổi tỉ lệ khung, thêm/bớt thành phần), chia đều cho cả 8 phong cách: cột chữ dọc Hàn/Trung, chữ xoay cạnh, chữ rỗng viền, bậc thang, khối căn đều, chia góc, vé/nhãn, dải mảnh, dải dọc cao, chữ nghiêng, ký tự lớn mờ, hai cột, trích dẫn, chữ cái lưới, chú thích bài đăng, số rỗng. Từ 30 lên hơn 120 kiểu bố cục khác nhau. Trong bảng mẫu, mỗi phong cách xếp xen kẽ các kiểu bố cục. Kỹ thuật: độ dày viền của chữ rỗng theo tỉ lệ khung (outlineRel); chữ xoay được kiểm tra theo khung sau khi xoay.

## 18. Album: gợi ý bố cục, kho ảnh, xuất nhiều thiết kế (12/2026)

- **Gợi ý bố cục** dưới trang: mẫu cùng số ảnh với trang đang mở, vẽ bằng chính ảnh của trang; rê chuột xem thử, bấm để áp.
- **Kho ảnh** (album): mọi ảnh đưa vào album, lưu trong file thiết kế. Ảnh đã dùng mờ đi kèm số lần dùng, hiện sao từ Bridge/Lightroom, lọc Tất cả / Chưa dùng / Đã dùng / ★4+, kéo vào khung, "Dàn album" từ đúng các ảnh đang hiện.
- **Xuất nhiều thiết kế** (Tệp → Xuất nhiều thiết kế…, Ctrl+Shift+E): chọn nhiều tệp .nidesign hoặc cả thư mục, mỗi thiết kế xuất mọi trang theo cài đặt mặc định của loại đó; tùy chọn ép chung một định dạng. Tệp hỏng không chặn các tệp còn lại.
- CI chỉ build khi bấm chạy tay hoặc khi gắn tag phiên bản.
