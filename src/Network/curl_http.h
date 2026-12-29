/*
 *  curl_http.h
 *
 */

#ifndef curl_http_H
#define curl_http_H

#if HAS_GATEWAY

#include <atomic>
#if !IBM
#include <pthread.h>
#endif

/*
 * curl_http_get_file
 *
 * curl_http_get_file runs a single asynchronous HTTP request for one file.  It provides delivery
 * in memory or on disk, and can unzip a delivery to disk.  
 *
 * Operation is truly async - a worker thread is spawned, and the worker thread blocks on network
 * I/O; the worker is destroyed once the connection is completed.
 *
 * Asynchronous progress can be queried from any thread via get_status and get_progress; a request to
 * abort is made by deleting the file.  Note that deleting the file is a -blocking- operation until
 * the request is fully canceled, so halting may take a little time.  In particular, CURL can't short-
 * circuit synchronous host DNS lookup, so when blocked on a true URL, some paranoia is called for!
 *
 * To determine: asynchronuos service is provided by CURL callbacks - mailing lists imply it's about
 * 1 per second.
 *
 */

class	curl_http_get_file {
public:

	enum {
		in_progress		= 0,		// In progress - use get_progress to see percent-DL
		done_OK			= 1,		// Sucessful download - buffer or dest file is now complete.
		done_error		= 2			// Failure of some kind - err code available...
	};

				curl_http_get_file(
							const string&			inURL,
							const string&			outDestFile);

				curl_http_get_file(
							const string&			inURL,
							vector<char>*			outDestBuffer);

				curl_http_get_file(
							const string&			inURL,
							const string *			inPostInfo,
							const string *			inPutInfo,
							vector<char>*			outBuffer,
							bool					inDirect = false);	// only to this address: through no proxy, and no redirect is followed
				
				~curl_http_get_file();
	
	// True if the cURL handle has finished downloading or deciding to fail. Next, check if hndl is_okay.
	bool		is_done(void);
	bool		is_ok(void);			// IF done, did the op finish without error?
	
	//Checks if error code matches a hueristic list indicating a local (client) network problem
	bool		is_net_fail(void);

	float		get_progress(void);		// if nt done, progress, percent, e.g 53.4f;
	int			get_error(void);		// If done and not ok, what is error
	void		get_error_data(vector<char>& out_data);	// If an error, any stuff the server sent -- might be text, HTML, who knows!
	bool		is_nothing_sent(void);	// If an upload failed: curl has never asked for the body, so no server can have a part of it
	bool		is_redirected(void);	// If the error is an HTTP status: it isn't from the address that was asked first, which may have the whole upload
	const string&	get_url() const; //The URL we are attempted to GET from

	// A transfer fails after so many seconds without progress, and an upload after so many without an answer once all is sent. While it connects,
	// a download has the last limit and an upload the first. 30, 180 and 60 at first; for tests
	static void		set_timeouts(int stall_seconds, int answer_seconds, int connect_seconds = 60);

private:

		std::atomic<int>		m_progress;		// Out of 100
		std::atomic<int>		m_status;		// Set last by the thread: once it isn't in_progress, all it has written can be read, and it writes no more
		std::atomic<int>		m_halt;
		int						m_errcode;
		
		#if IBM
		HANDLE					m_thread;
		#else
		pthread_t				m_thread;
		#endif
		
		static	size_t		write_cb(void *contents, size_t size, size_t nmemb, void *userp);
		static	size_t		read_cb(void *contents, size_t size, size_t nmemb, void *userp);
		static	int			progress_cb(void* ptr, double TotalToDownload, double NowDownloaded, double TotalToUpload, double NowUploaded);

		#if IBM
		static	DWORD WINAPI	thread_proc(void * param);
		#else
		static	void *		thread_proc(void * param);
		#endif
	
		vector<char>			m_dl_buffer;
		vector<char>*			m_dest_buffer;
		
		string					m_dest_path;
		string					m_url;
		string					m_post;
		string					m_put;
		bool					m_direct = false;
		bool					m_is_put = false;		// m_put gets shorter while it is sent
		bool					m_is_sending = false;	// curl has asked for a part of m_put
		bool					m_is_redirected = false;
		
		double					m_last_dl_amount;
		double					m_last_ul_amount = 0.0;
		time_t					m_last_data_time;

		curl_http_get_file operator=(const curl_http_get_file & rhs);
		curl_http_get_file (const curl_http_get_file & copy);
};

// Checks a short list of things that might indicate a net connectivity problem.
bool	UTL_http_is_error_bad_net(int err);

#endif /* HAS_GATEWAY */

#endif /* UTL_http_H */
